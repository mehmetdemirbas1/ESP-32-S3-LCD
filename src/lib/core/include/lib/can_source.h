/*
 * Software CAN devices: they look exactly like a CAN controller (hal_can_t)
 * to the application, so the whole receive / decode / display chain runs
 * without a car, a transceiver or even the target board.
 *
 *   replay     plays a recorded frame table (made from a candump log by
 *              tools/can_log2c.py, kept in Flash) with its original timing
 *   generator  makes up frames for a vehicle table from a built-in drive
 *              cycle (speed, rpm, temperature, blinkers, ...), by encoding
 *              the signal values with can_signal_encode()
 *
 * Both are receive-only (transmit: STATUS_NOT_SUPPORTED) and pass every
 * frame (set_filter: STATUS_NOT_SUPPORTED). receive() sleeps with
 * osal_delay_ms() until the next frame is due, so it must run in a task.
 * The returned timestamp_us is the time the frame was due, in hal_time_us().
 */
#ifndef LIB_CAN_SOURCE_H
#define LIB_CAN_SOURCE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "port/hal_can.h"
#include "lib/can_decode.h"

/* --- Replay ------------------------------------------------------------------ */

typedef struct {
    const can_frame_t *frames;    /* timestamps: any origin, non-decreasing */
    size_t             count;
    bool               loop;      /* start over after the last frame */
    /* State (private) */
    bool               started;
    size_t             next;
    uint64_t           base_us;   /* hal_time_us() at which frames[0] is due */
    uint32_t           delivered;
} can_replay_t;

/* Fills *dev so that hal_can_*(dev, ...) talks to the replay. */
void can_replay_create(can_replay_t *replay, const can_frame_t *frames, size_t count, bool loop,
                       hal_can_t *dev);

/* --- Generator ------------------------------------------------------------- */

#define CAN_SIM_MESSAGES_MAX 32u

/* Length of the built-in drive cycle; it repeats. */
#define CAN_SIM_CYCLE_MS 60000u

typedef struct {
    const vehicle_def_t *vehicle;
    uint32_t             period_ms;  /* every message is sent once per period */
    /* State (private) */
    bool                 started;
    uint64_t             start_us;
    uint64_t             cycle_us;   /* start of the current period */
    size_t               next;       /* next message of the period */
    size_t               message_count;
    uint32_t             ids[CAN_SIM_MESSAGES_MAX];
    bool                 extended[CAN_SIM_MESSAGES_MAX];
    uint32_t             delivered;
} can_sim_t;

/*
 * Every distinct frame of `vehicle` is produced once per `period_ms`
 * (frames beyond CAN_SIM_MESSAGES_MAX are left out).
 */
void can_sim_create(can_sim_t *sim, const vehicle_def_t *vehicle, uint32_t period_ms,
                    hal_can_t *dev);

/* Value of `signal` in the drive cycle at `t_ms` after the start (also used by tests). */
float can_sim_profile(vehicle_signal_t signal, uint32_t t_ms);

#endif /* LIB_CAN_SOURCE_H */
