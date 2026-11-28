/*
 * PC simulator CAN device: plays a candump log file with its original timing.
 *
 *   SIM_CAN_REPLAY=<file.log>    log to play (candump -l / tools/can_record.py)
 *   SIM_CAN_REPLAY_LOOP=0        play once (default: start over at the end)
 *
 * Without SIM_CAN_REPLAY, init() returns STATUS_NOT_SUPPORTED: the board has
 * no bus. The whole file is read into memory at init(); timestamps are
 * re-based so the first frame comes right after start(). Receive-only, every
 * frame passes (no filters), like the software sources in lib/can_source.h.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "port/hal_time.h"
#include "port/osal.h"
#include "sim.h"

#define LINE_MAX_CHARS 256
#define LOOP_GAP_US    100000u

static struct {
    can_frame_t *frames;
    size_t       count;
    bool         loop;
    bool         started;
    size_t       next;
    uint64_t     base_us;
    uint32_t     delivered;
} s_replay;

static int hex_value(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    c = (char)toupper((unsigned char)c);
    return (c >= 'A' && c <= 'F') ? c - 'A' + 10 : -1;
}

/* "(sec.frac) iface ID#DATA" -> frame. Returns false for anything else. */
static bool parse_line(const char *line, can_frame_t *frame)
{
    const char        *p = line;
    char              *end;
    unsigned long long sec;
    uint32_t           frac_us = 0;
    int                frac_digits = 0;
    size_t             id_len = 0;
    uint32_t           id = 0;

    memset(frame, 0, sizeof(*frame));
    while (isspace((unsigned char)*p)) {
        p++;
    }
    if (*p++ != '(') {
        return false;
    }
    sec = strtoull(p, &end, 10);
    if (end == p || *end != '.') {
        return false;
    }
    p = end + 1;
    while (isdigit((unsigned char)*p)) {
        if (frac_digits < 6) {
            frac_us = frac_us * 10u + (uint32_t)(*p - '0');
            frac_digits++;
        }
        p++;
    }
    while (frac_digits++ < 6) {
        frac_us *= 10u;
    }
    if (*p++ != ')') {
        return false;
    }
    frame->timestamp_us = (uint64_t)sec * 1000000u + frac_us;

    while (isspace((unsigned char)*p)) {
        p++;
    }
    while (*p != '\0' && !isspace((unsigned char)*p)) { /* interface name */
        p++;
    }
    while (isspace((unsigned char)*p)) {
        p++;
    }
    while (hex_value(*p) >= 0 && id_len < 8u) {
        id = (id << 4) | (uint32_t)hex_value(*p++);
        id_len++;
    }
    if (id_len == 0u || *p++ != '#' || *p == '#') { /* "##" = CAN FD: not supported */
        return false;
    }
    frame->extended = id_len > 3u;
    frame->id = id;
    if ((frame->extended && id > 0x1FFFFFFFu) || (!frame->extended && id > 0x7FFu)) {
        return false;
    }

    if (*p == 'R' || *p == 'r') {
        frame->rtr = true;
        frame->dlc = isdigit((unsigned char)p[1]) ? (uint8_t)(p[1] - '0') : 0u;
        return frame->dlc <= 8u;
    }
    while (hex_value(p[0]) >= 0 && hex_value(p[1]) >= 0) {
        if (frame->dlc >= 8u) {
            return false;
        }
        frame->data[frame->dlc++] = (uint8_t)((hex_value(p[0]) << 4) | hex_value(p[1]));
        p += 2;
    }
    return true;
}

static status_t load(const char *path)
{
    FILE        *f = fopen(path, "r");
    char         line[LINE_MAX_CHARS];
    size_t       capacity = 0;
    can_frame_t  frame;

    if (f == NULL) {
        fprintf(stderr, "SIM_CAN_REPLAY: cannot open %s\n", path);
        return STATUS_INVALID_ARG;
    }
    free(s_replay.frames);
    s_replay.frames = NULL;
    s_replay.count = 0;
    while (fgets(line, sizeof(line), f) != NULL) {
        if (!parse_line(line, &frame)) {
            continue;
        }
        if (s_replay.count == capacity) {
            size_t       grown = (capacity == 0u) ? 1024u : capacity * 2u;
            can_frame_t *mem = realloc(s_replay.frames, grown * sizeof(can_frame_t));

            if (mem == NULL) {
                fclose(f);
                return STATUS_NO_MEMORY;
            }
            s_replay.frames = mem;
            capacity = grown;
        }
        s_replay.frames[s_replay.count++] = frame;
    }
    fclose(f);
    printf("SIM_CAN_REPLAY: %s, %zu frames\n", path, s_replay.count);
    return (s_replay.count != 0u) ? STATUS_OK : STATUS_INVALID_ARG;
}

static status_t replay_init(void *ctx, const can_config_t *cfg)
{
    const char *path = getenv("SIM_CAN_REPLAY");
    const char *loop = getenv("SIM_CAN_REPLAY_LOOP");

    (void)ctx;
    if (cfg == NULL) {
        return STATUS_INVALID_ARG;
    }
    if (path == NULL || path[0] == '\0') {
        return STATUS_NOT_SUPPORTED; /* no bus attached to the simulator */
    }
    s_replay.loop = (loop == NULL) || (strcmp(loop, "0") != 0);
    s_replay.started = false;
    s_replay.delivered = 0;
    {
        status_t st;

        /* File I/O and realloc are host library calls (sim.h). */
        sim_host_lock();
        st = load(path);
        sim_host_unlock();
        return st;
    }
}

static status_t replay_start(void *ctx)
{
    (void)ctx;
    if (s_replay.count == 0u) {
        return STATUS_NOT_READY;
    }
    s_replay.next = 0;
    s_replay.base_us = hal_time_us();
    s_replay.started = true;
    return STATUS_OK;
}

static status_t replay_stop(void *ctx)
{
    (void)ctx;
    s_replay.started = false;
    return STATUS_OK;
}

static status_t replay_receive(void *ctx, can_frame_t *frame, uint32_t timeout_ms)
{
    uint64_t now;
    uint64_t due;
    uint64_t deadline;

    (void)ctx;
    if (frame == NULL) {
        return STATUS_INVALID_ARG;
    }
    if (!s_replay.started) {
        return STATUS_NOT_READY;
    }
    now = hal_time_us();
    deadline = now + (uint64_t)timeout_ms * 1000u;
    if (s_replay.next >= s_replay.count) {
        if (!s_replay.loop) {
            osal_delay_ms(timeout_ms);
            return STATUS_TIMEOUT;
        }
        s_replay.next = 0;
        s_replay.base_us = now + LOOP_GAP_US;
    }
    due = s_replay.base_us +
          (s_replay.frames[s_replay.next].timestamp_us - s_replay.frames[0].timestamp_us);
    while (now < due) {
        if (due > deadline) {
            osal_delay_ms(timeout_ms);
            return STATUS_TIMEOUT;
        }
        osal_delay_ms((uint32_t)((due - now + 999u) / 1000u));
        now = hal_time_us();
    }
    *frame = s_replay.frames[s_replay.next++];
    frame->timestamp_us = due;
    s_replay.delivered++;
    return STATUS_OK;
}

static status_t replay_get_status(void *ctx, can_status_t *status)
{
    (void)ctx;
    if (status == NULL) {
        return STATUS_INVALID_ARG;
    }
    memset(status, 0, sizeof(*status));
    status->state = CAN_BUS_ERROR_ACTIVE;
    status->rx_frames = s_replay.delivered;
    return STATUS_OK;
}

static const hal_can_ops_t s_ops = {
    .init       = replay_init,
    .start      = replay_start,
    .stop       = replay_stop,
    .set_filter = NULL,
    .receive    = replay_receive,
    .transmit   = NULL,
    .get_status = replay_get_status,
};

hal_can_t g_sim_can = { .ops = &s_ops, .ctx = NULL };
