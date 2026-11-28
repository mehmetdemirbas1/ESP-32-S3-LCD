/*
 * CAN bit timing calculation, shared by every CAN controller port.
 *
 * One bit = SYNC (1 tq) + TSEG1 (propagation + phase 1) + TSEG2 (phase 2).
 * The sample point sits between TSEG1 and TSEG2. A port passes its
 * controller's register limits and gets prescaler and segment lengths
 * back; the register encoding stays in the port.
 */
#ifndef DRIVER_CAN_TIMING_H
#define DRIVER_CAN_TIMING_H

#include <stdint.h>

#include "port/status.h"

/* CiA 301 recommendation for bit rates up to 800 kbit/s. */
#define CAN_TIMING_SAMPLE_POINT_DEFAULT_PERMILLE 875u

/* Sample point distances up to this are treated as a hit (see can_timing_calc). */
#define CAN_TIMING_SAMPLE_POINT_TOLERANCE_PERMILLE 15u

/* Largest bit rate error accepted, in ppm (the CAN oscillator tolerance budget is ~0.5 %). */
#define CAN_TIMING_MAX_ERROR_PPM 5000u

typedef struct {
    uint16_t prescaler_max; /* minimum is 1 */
    uint8_t  tseg1_min;
    uint8_t  tseg1_max;
    uint8_t  tseg2_min;
    uint8_t  tseg2_max;
    uint8_t  sjw_max;
} can_timing_limits_t;

typedef struct {
    uint16_t prescaler;   /* controller clock divider: tq = prescaler / clock */
    uint8_t  tseg1;       /* in tq */
    uint8_t  tseg2;       /* in tq */
    uint8_t  sjw;         /* in tq */
    uint32_t bitrate;     /* bit rate actually produced, bit/s */
    uint16_t sample_point_permille;
} can_timing_t;

/*
 * Picks the prescaler and segments for `bitrate` from a controller clock of
 * `clock_hz`. Prefers, in this order: smallest bit rate error, sample point
 * closest to `sample_point_permille`, most time quanta per bit. Sample
 * points within CAN_TIMING_SAMPLE_POINT_TOLERANCE_PERMILLE of the target
 * count as equally good, so more time quanta (finer resynchronisation,
 * larger SJW) win over a slightly closer sample point.
 *
 * STATUS_INVALID_ARG when no setting within CAN_TIMING_MAX_ERROR_PPM exists.
 */
status_t can_timing_calc(uint32_t clock_hz, uint32_t bitrate, uint16_t sample_point_permille,
                         const can_timing_limits_t *limits, can_timing_t *out);

#endif /* DRIVER_CAN_TIMING_H */
