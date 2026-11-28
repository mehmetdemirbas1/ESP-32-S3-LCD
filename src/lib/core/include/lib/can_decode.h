/*
 * Table-driven CAN signal decoder.
 *
 * A vehicle is described by a table of signal definitions (which frame,
 * which bits, how to scale them, which vehicle_signal_t they feed). The
 * decoder itself knows nothing about any car: supporting another car means
 * writing another table (src/app/vehicles/).
 *
 * Bit numbering follows the DBC convention, so values can be copied from a
 * .dbc file unchanged:
 *   Intel (little endian)  start_bit = least significant bit, numbered
 *                          byte * 8 + bit (bit 0 = LSB of byte 0)
 *   Motorola (big endian)  start_bit = most significant bit, same numbering
 *                          ("sawtooth": bit 7 of byte 0 is 7, then 6..0,
 *                          then bit 7 of byte 1 is 15, ...)
 * physical = raw * scale + offset.
 */
#ifndef LIB_CAN_DECODE_H
#define LIB_CAN_DECODE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "port/hal_can.h"
#include "port/status.h"
#include "lib/vehicle_data.h"

typedef enum {
    CAN_BYTE_ORDER_INTEL = 0,
    CAN_BYTE_ORDER_MOTOROLA,
} can_byte_order_t;

typedef struct {
    vehicle_signal_t signal;     /* where the value goes */
    uint32_t         id;         /* frame identifier */
    bool             extended;   /* 29-bit identifier */
    uint8_t          start_bit;  /* see the numbering above */
    uint8_t          length;     /* bits, 1..64 */
    can_byte_order_t byte_order;
    bool             is_signed;  /* two's complement raw value */
    float            scale;
    float            offset;
    /*
     * The value goes stale this long after the last frame (vehicle_data).
     * About three times the frame period; 0 = never.
     */
    uint16_t         timeout_ms;
    /* Raw value the car sends for "not available" (when has_invalid is set). */
    bool             has_invalid;
    uint64_t         invalid_raw;
} can_signal_def_t;

typedef struct {
    const char             *name;
    uint32_t                bitrate;  /* bus the table was made for, bit/s */
    const can_signal_def_t *signals;
    size_t                  signal_count;
} vehicle_def_t;

/* Raw bits of a signal. STATUS_INVALID_ARG when the frame is too short for it. */
status_t can_signal_raw(const can_signal_def_t *def, const can_frame_t *frame, uint64_t *raw);

/*
 * Physical value of a signal. STATUS_NOT_READY when the car marked it
 * invalid (invalid_raw), STATUS_INVALID_ARG when the frame is too short.
 */
status_t can_signal_decode(const can_signal_def_t *def, const can_frame_t *frame, float *value);

/*
 * The opposite direction, for simulators and tests: writes `value` into the
 * signal's bits of frame->data (rounded, clamped to the raw range) and
 * grows frame->dlc when needed. Other bits are left alone.
 */
status_t can_signal_encode(const can_signal_def_t *def, float value, can_frame_t *frame);

/*
 * Decodes every signal of `vehicle` that lives in `frame` into vehicle_data.
 * Returns the number of signals updated (0 for a frame the table does not use).
 */
size_t can_decode_frame(const vehicle_def_t *vehicle, const can_frame_t *frame);

/*
 * Checks a table: lengths and positions inside 8 bytes, non-zero scale,
 * known signal, no two signals of one frame sharing a bit. Returns the
 * index of the first bad entry in *bad_index (when not NULL).
 */
status_t can_decode_check(const vehicle_def_t *vehicle, size_t *bad_index);

#endif /* LIB_CAN_DECODE_H */
