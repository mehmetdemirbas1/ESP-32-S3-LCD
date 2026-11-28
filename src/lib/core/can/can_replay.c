#include "lib/can_source.h"

#include "port/hal_time.h"
#include "port/osal.h"

/* Pause between the last frame and the first one of the next loop. */
#define LOOP_GAP_US 100000u

static status_t replay_init(void *ctx, const can_config_t *cfg)
{
    can_replay_t *r = ctx;

    if (cfg == NULL) {
        return STATUS_INVALID_ARG;
    }
    r->started = false;
    r->next = 0;
    r->delivered = 0;
    return STATUS_OK;
}

static status_t replay_start(void *ctx)
{
    can_replay_t *r = ctx;

    r->next = 0;
    r->base_us = hal_time_us();
    r->started = true;
    return STATUS_OK;
}

static status_t replay_stop(void *ctx)
{
    can_replay_t *r = ctx;

    r->started = false;
    return STATUS_OK;
}

static status_t replay_receive(void *ctx, can_frame_t *frame, uint32_t timeout_ms)
{
    can_replay_t *r = ctx;
    uint64_t      due;
    uint64_t      now;
    uint64_t      deadline;

    if (frame == NULL) {
        return STATUS_INVALID_ARG;
    }
    if (!r->started) {
        return STATUS_NOT_READY;
    }

    now = hal_time_us();
    deadline = now + (uint64_t)timeout_ms * 1000u;
    if (r->next >= r->count) {
        if (!r->loop || r->count == 0u) {
            osal_delay_ms(timeout_ms);
            return STATUS_TIMEOUT;
        }
        r->next = 0;
        r->base_us = now + LOOP_GAP_US;
    }

    due = r->base_us + (r->frames[r->next].timestamp_us - r->frames[0].timestamp_us);
    while (now < due) {
        if (due > deadline) {
            osal_delay_ms(timeout_ms);
            return STATUS_TIMEOUT;
        }
        osal_delay_ms((uint32_t)((due - now + 999u) / 1000u));
        now = hal_time_us();
    }

    *frame = r->frames[r->next];
    frame->timestamp_us = due;
    r->next++;
    r->delivered++;
    return STATUS_OK;
}

static status_t replay_get_status(void *ctx, can_status_t *status)
{
    const can_replay_t *r = ctx;

    if (status == NULL) {
        return STATUS_INVALID_ARG;
    }
    status->state = CAN_BUS_ERROR_ACTIVE;
    status->tx_error_count = 0;
    status->rx_error_count = 0;
    status->rx_frames = r->delivered;
    status->rx_overruns = 0;
    status->bus_off_events = 0;
    return STATUS_OK;
}

static const hal_can_ops_t s_replay_ops = {
    .init       = replay_init,
    .start      = replay_start,
    .stop       = replay_stop,
    .set_filter = NULL,
    .receive    = replay_receive,
    .transmit   = NULL,
    .get_status = replay_get_status,
};

void can_replay_create(can_replay_t *replay, const can_frame_t *frames, size_t count, bool loop,
                       hal_can_t *dev)
{
    replay->frames = frames;
    replay->count = (frames != NULL) ? count : 0u;
    replay->loop = loop;
    replay->started = false;
    replay->next = 0;
    replay->base_us = 0;
    replay->delivered = 0;
    dev->ops = &s_replay_ops;
    dev->ctx = replay;
}
