#include "port/can_timing.h"

#include <stdbool.h>
#include <stddef.h>

static uint32_t abs_diff(uint32_t a, uint32_t b)
{
    return (a > b) ? (a - b) : (b - a);
}

/* Is a candidate (error, sample point distance, tq) better than the best so far? */
static bool better(uint32_t err_ppm, uint32_t sp_dist, uint32_t tq, uint32_t best_err_ppm,
                   uint32_t best_sp_dist, uint32_t best_tq)
{
    if (err_ppm != best_err_ppm) {
        return err_ppm < best_err_ppm;
    }
    if (sp_dist != best_sp_dist) {
        return sp_dist < best_sp_dist;
    }
    return tq > best_tq;
}

status_t can_timing_calc(uint32_t clock_hz, uint32_t bitrate, uint16_t sample_point_permille,
                         const can_timing_limits_t *limits, can_timing_t *out)
{
    uint32_t tq_min;
    uint32_t tq_max;
    uint32_t best_err = UINT32_MAX;
    uint32_t best_sp_dist = UINT32_MAX;
    uint32_t best_tq = 0;
    bool     found = false;

    if (limits == NULL || out == NULL || clock_hz == 0u || bitrate == 0u ||
        sample_point_permille == 0u || sample_point_permille >= 1000u ||
        limits->prescaler_max == 0u || limits->sjw_max == 0u || limits->tseg1_min == 0u ||
        limits->tseg2_min == 0u || limits->tseg1_min > limits->tseg1_max || limits->tseg2_min > limits->tseg2_max) {
        return STATUS_INVALID_ARG;
    }

    tq_min = 1u + limits->tseg1_min + limits->tseg2_min;
    tq_max = 1u + limits->tseg1_max + limits->tseg2_max;

    for (uint32_t tq = tq_min; tq <= tq_max; tq++) {
        uint64_t per_bit = (uint64_t)bitrate * tq;
        uint32_t prescaler = (uint32_t)(((uint64_t)clock_hz + per_bit / 2u) / per_bit);
        uint32_t actual;
        uint32_t err_ppm;
        uint32_t tseg1;
        uint32_t tseg2;
        uint32_t sp;
        uint32_t sp_dist;

        if (prescaler == 0u || prescaler > limits->prescaler_max) {
            continue;
        }
        actual = clock_hz / (prescaler * tq);
        err_ppm = (uint32_t)(((uint64_t)abs_diff(actual, bitrate) * 1000000u) / bitrate);
        if (err_ppm > CAN_TIMING_MAX_ERROR_PPM) {
            continue;
        }

        /* Sample point = (1 + tseg1) / tq, rounded to the nearest whole tq. */
        tseg1 = (uint32_t)((tq * sample_point_permille + 500u) / 1000u);
        tseg1 = (tseg1 > 1u) ? (tseg1 - 1u) : 0u;
        if (tseg1 > limits->tseg1_max) {
            tseg1 = limits->tseg1_max;
        }
        if (tseg1 < limits->tseg1_min) {
            tseg1 = limits->tseg1_min;
        }
        tseg2 = tq - 1u - tseg1;
        if (tseg2 > limits->tseg2_max) {
            tseg2 = limits->tseg2_max;
            tseg1 = tq - 1u - tseg2;
        }
        if (tseg2 < limits->tseg2_min) {
            tseg2 = limits->tseg2_min;
            tseg1 = tq - 1u - tseg2;
        }
        if (tseg1 < limits->tseg1_min || tseg1 > limits->tseg1_max) {
            continue;
        }

        sp = ((1u + tseg1) * 1000u) / tq;
        sp_dist = abs_diff(sp, sample_point_permille);
        if (sp_dist <= CAN_TIMING_SAMPLE_POINT_TOLERANCE_PERMILLE) {
            sp_dist = 0;
        }
        if (better(err_ppm, sp_dist, tq, best_err, best_sp_dist, best_tq)) {
            best_err = err_ppm;
            best_sp_dist = sp_dist;
            best_tq = tq;
            out->prescaler = (uint16_t)prescaler;
            out->tseg1 = (uint8_t)tseg1;
            out->tseg2 = (uint8_t)tseg2;
            out->sjw = (uint8_t)((tseg2 < limits->sjw_max) ? tseg2 : limits->sjw_max);
            out->bitrate = actual;
            out->sample_point_permille = (uint16_t)sp;
            found = true;
        }
    }
    return found ? STATUS_OK : STATUS_INVALID_ARG;
}
