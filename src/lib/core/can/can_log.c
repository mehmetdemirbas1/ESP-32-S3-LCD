#include "lib/can_log.h"

#include <string.h>

#define IFACE_MAX 8u

static const char s_hex[] = "0123456789ABCDEF";

/* Writes `digits` decimal digits of v, zero padded. */
static char *put_dec(char *p, uint32_t v, uint32_t digits)
{
    for (uint32_t i = digits; i > 0u; i--) {
        p[i - 1u] = (char)('0' + (v % 10u));
        v /= 10u;
    }
    return p + digits;
}

static char *put_hex(char *p, uint32_t v, uint32_t digits)
{
    for (uint32_t i = digits; i > 0u; i--) {
        p[i - 1u] = s_hex[v & 0xFu];
        v >>= 4;
    }
    return p + digits;
}

size_t can_log_format(const can_frame_t *frame, const char *iface, char *buf, size_t size)
{
    char     line[CAN_LOG_LINE_MAX];
    char    *p = line;
    size_t   iface_len;
    uint64_t seconds;
    size_t   len;

    if (frame == NULL || iface == NULL || buf == NULL || frame->dlc > 8u) {
        return 0;
    }
    iface_len = strlen(iface);
    if (iface_len == 0u || iface_len > IFACE_MAX) {
        return 0;
    }

    /* (ssssssssss.uuuuuu): ten digits of seconds cover 317 years. */
    seconds = frame->timestamp_us / 1000000u;
    *p++ = '(';
    p = put_dec(p, (uint32_t)((seconds % UINT64_C(10000000000)) / 100000u), 5u);
    p = put_dec(p, (uint32_t)(seconds % 100000u), 5u);
    *p++ = '.';
    p = put_dec(p, (uint32_t)(frame->timestamp_us % 1000000u), 6u);
    *p++ = ')';
    *p++ = ' ';
    memcpy(p, iface, iface_len);
    p += iface_len;
    *p++ = ' ';

    p = frame->extended ? put_hex(p, frame->id & 0x1FFFFFFFu, 8u)
                        : put_hex(p, frame->id & 0x7FFu, 3u);
    *p++ = '#';
    if (frame->rtr) {
        *p++ = 'R';
    } else {
        for (uint32_t i = 0; i < frame->dlc; i++) {
            p = put_hex(p, frame->data[i], 2u);
        }
    }
    *p++ = '\n';

    len = (size_t)(p - line);
    if (len + 1u > size) {
        return 0;
    }
    memcpy(buf, line, len);
    buf[len] = '\0';
    return len;
}
