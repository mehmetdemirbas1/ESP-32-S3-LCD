#include "lib/can_source.h"

#include <string.h>

#include "port/hal_time.h"
#include "port/osal.h"

/* --- Drive cycle ------------------------------------------------------------------
 *
 *   0 .. 20 s   accelerate 0 -> 120 km/h, shifting up
 *  20 .. 30 s   cruise at 120 km/h
 *  30 .. 45 s   brake to 0, shifting down
 *  45 .. 60 s   stand still, idle, parking brake on
 * Left blinker 22..28 s, right blinker 38..44 s, cruise control while
 * cruising, a door open and the seatbelt off while standing. The engine
 * warms up over the first two minutes (oil slower than coolant); fuel,
 * odometer, trips and the clock change slowly.
 */

#define SPEED_MAX_KMH   120.0f
#define IDLE_RPM        850.0f
#define WARM_UP_MS      120000u
#define OIL_WARM_UP_MS  300000u
#define TANK_LITRES     50.0f
#define AVG_L_PER_100   6.4f
#define BLINK_PERIOD_MS 700u

/* km/h at 1000 1/min in each forward gear */
static const float s_kmh_per_krpm[] = { 7.5f, 13.0f, 20.0f, 27.0f, 34.0f, 41.0f };

static float speed_at(uint32_t cycle_ms)
{
    if (cycle_ms < 20000u) {
        return SPEED_MAX_KMH * (float)cycle_ms / 20000.0f;
    }
    if (cycle_ms < 30000u) {
        return SPEED_MAX_KMH;
    }
    if (cycle_ms < 45000u) {
        return SPEED_MAX_KMH * (float)(45000u - cycle_ms) / 15000.0f;
    }
    return 0.0f;
}

static int gear_at(float speed)
{
    static const float upshift_kmh[] = { 15.0f, 30.0f, 50.0f, 75.0f, 100.0f };
    int gear = 1;

    if (speed < 0.5f) {
        return 0;
    }
    for (size_t i = 0; i < sizeof(upshift_kmh) / sizeof(upshift_kmh[0]); i++) {
        if (speed >= upshift_kmh[i]) {
            gear = (int)i + 2;
        }
    }
    return gear;
}

static bool blinking(uint32_t cycle_ms, uint32_t from_ms, uint32_t to_ms)
{
    return cycle_ms >= from_ms && cycle_ms < to_ms &&
           ((cycle_ms - from_ms) % BLINK_PERIOD_MS) < (BLINK_PERIOD_MS / 2u);
}

float can_sim_profile(vehicle_signal_t signal, uint32_t t_ms)
{
    uint32_t cycle_ms = t_ms % CAN_SIM_CYCLE_MS;
    float    speed = speed_at(cycle_ms);
    int      gear = gear_at(speed);

    switch (signal) {
    case VEHICLE_SPEED:
        return speed;
    case VEHICLE_ENGINE_RPM:
        if (gear == 0) {
            return IDLE_RPM;
        } else {
            float rpm = speed / s_kmh_per_krpm[gear - 1] * 1000.0f;
            return (rpm > IDLE_RPM) ? rpm : IDLE_RPM;
        }
    case VEHICLE_GEAR:
        return (float)gear;
    case VEHICLE_COOLANT_TEMP:
        return (t_ms >= WARM_UP_MS) ? 90.0f : 20.0f + 70.0f * (float)t_ms / (float)WARM_UP_MS;
    case VEHICLE_OIL_TEMP:
        return (t_ms >= OIL_WARM_UP_MS) ? 96.0f
                                        : 20.0f + 76.0f * (float)t_ms / (float)OIL_WARM_UP_MS;
    case VEHICLE_FUEL_LEVEL:
        return 62.0f - (float)(t_ms % 3600000u) / 360000.0f; /* -1 % per 6 minutes */
    case VEHICLE_FUEL_CONSUMPTION:
        if (cycle_ms < 20000u) {
            return 9.5f; /* accelerating */
        }
        return (cycle_ms < 30000u) ? 5.8f : 0.0f; /* cruising; fuel cut braking, standing */
    case VEHICLE_FUEL_CONSUMPTION_AVG:
        return AVG_L_PER_100;
    case VEHICLE_RANGE:
        return can_sim_profile(VEHICLE_FUEL_LEVEL, t_ms) / 100.0f * TANK_LITRES /
               AVG_L_PER_100 * 100.0f;
    case VEHICLE_ODOMETER:
        return 84215.0f + (float)(t_ms / 60000u) * 0.8f; /* 0.8 km per cycle */
    case VEHICLE_TRIP_A:
        return 312.4f + (float)(t_ms / 60000u) * 0.8f;
    case VEHICLE_TRIP_B:
        return 1208.7f + (float)(t_ms / 60000u) * 0.8f;
    case VEHICLE_TIME_OF_DAY:
        return (float)((18u * 60u + 42u + t_ms / 60000u) % 1440u);
    case VEHICLE_OUTSIDE_TEMP:
        return 12.0f;
    case VEHICLE_BATTERY_VOLTAGE:
        return 14.1f;
    case VEHICLE_TURN_LEFT:
        return blinking(cycle_ms, 22000u, 28000u) ? 1.0f : 0.0f;
    case VEHICLE_TURN_RIGHT:
        return blinking(cycle_ms, 38000u, 44000u) ? 1.0f : 0.0f;
    case VEHICLE_LOW_BEAM:
        return 1.0f;
    case VEHICLE_PARKING_BRAKE:
        return (cycle_ms >= 46000u) ? 1.0f : 0.0f;
    case VEHICLE_CRUISE_ACTIVE:
        return (cycle_ms >= 21000u && cycle_ms < 30000u) ? 1.0f : 0.0f;
    case VEHICLE_DOOR_OPEN:
        return (cycle_ms >= 49000u && cycle_ms < 56000u) ? 1.0f : 0.0f;
    case VEHICLE_SEATBELT_UNFASTENED:
        return (cycle_ms >= 48000u) ? 1.0f : 0.0f;
    case VEHICLE_WARN_GLOW_PLUG:
        return (t_ms < 3000u) ? 1.0f : 0.0f;
    default:
        return 0.0f; /* lamps and doors off */
    }
}

/* --- Device ---------------------------------------------------------------------- */

static void collect_messages(can_sim_t *sim)
{
    const vehicle_def_t *v = sim->vehicle;

    sim->message_count = 0;
    for (size_t i = 0; i < v->signal_count; i++) {
        const can_signal_def_t *def = &v->signals[i];
        bool                    seen = false;

        for (size_t m = 0; m < sim->message_count; m++) {
            if (sim->ids[m] == def->id && sim->extended[m] == def->extended) {
                seen = true;
                break;
            }
        }
        if (!seen && sim->message_count < CAN_SIM_MESSAGES_MAX) {
            sim->ids[sim->message_count] = def->id;
            sim->extended[sim->message_count] = def->extended;
            sim->message_count++;
        }
    }
}

static void build_frame(const can_sim_t *sim, size_t message, uint32_t t_ms, can_frame_t *frame)
{
    const vehicle_def_t *v = sim->vehicle;

    memset(frame, 0, sizeof(*frame));
    frame->id = sim->ids[message];
    frame->extended = sim->extended[message];
    for (size_t i = 0; i < v->signal_count; i++) {
        const can_signal_def_t *def = &v->signals[i];

        if (def->id == frame->id && def->extended == frame->extended) {
            (void)can_signal_encode(def, can_sim_profile(def->signal, t_ms), frame);
        }
    }
}

static status_t sim_init(void *ctx, const can_config_t *cfg)
{
    can_sim_t *sim = ctx;

    if (cfg == NULL) {
        return STATUS_INVALID_ARG;
    }
    if (sim->vehicle == NULL || sim->period_ms == 0u) {
        return STATUS_NOT_READY;
    }
    collect_messages(sim);
    sim->started = false;
    sim->delivered = 0;
    return STATUS_OK;
}

static status_t sim_start(void *ctx)
{
    can_sim_t *sim = ctx;

    sim->start_us = hal_time_us();
    sim->cycle_us = sim->start_us;
    sim->next = 0;
    sim->started = true;
    return STATUS_OK;
}

static status_t sim_stop(void *ctx)
{
    can_sim_t *sim = ctx;

    sim->started = false;
    return STATUS_OK;
}

static status_t sim_receive(void *ctx, can_frame_t *frame, uint32_t timeout_ms)
{
    can_sim_t *sim = ctx;
    uint64_t   now;
    uint64_t   deadline;

    if (frame == NULL) {
        return STATUS_INVALID_ARG;
    }
    if (!sim->started) {
        return STATUS_NOT_READY;
    }
    if (sim->message_count == 0u) {
        osal_delay_ms(timeout_ms);
        return STATUS_TIMEOUT;
    }

    now = hal_time_us();
    deadline = now + (uint64_t)timeout_ms * 1000u;
    if (sim->next >= sim->message_count) {
        sim->next = 0;
        sim->cycle_us += (uint64_t)sim->period_ms * 1000u;
        if (sim->cycle_us + (uint64_t)sim->period_ms * 1000u < now) {
            sim->cycle_us = now; /* fell more than a period behind: do not burst */
        }
    }
    while (now < sim->cycle_us) {
        if (sim->cycle_us > deadline) {
            osal_delay_ms(timeout_ms);
            return STATUS_TIMEOUT;
        }
        osal_delay_ms((uint32_t)((sim->cycle_us - now + 999u) / 1000u));
        now = hal_time_us();
    }

    build_frame(sim, sim->next, (uint32_t)((sim->cycle_us - sim->start_us) / 1000u), frame);
    frame->timestamp_us = sim->cycle_us;
    sim->next++;
    sim->delivered++;
    return STATUS_OK;
}

static status_t sim_get_status(void *ctx, can_status_t *status)
{
    const can_sim_t *sim = ctx;

    if (status == NULL) {
        return STATUS_INVALID_ARG;
    }
    status->state = CAN_BUS_ERROR_ACTIVE;
    status->tx_error_count = 0;
    status->rx_error_count = 0;
    status->rx_frames = sim->delivered;
    status->rx_overruns = 0;
    status->bus_off_events = 0;
    return STATUS_OK;
}

static const hal_can_ops_t s_sim_ops = {
    .init       = sim_init,
    .start      = sim_start,
    .stop       = sim_stop,
    .set_filter = NULL,
    .receive    = sim_receive,
    .transmit   = NULL,
    .get_status = sim_get_status,
};

void can_sim_create(can_sim_t *sim, const vehicle_def_t *vehicle, uint32_t period_ms,
                    hal_can_t *dev)
{
    memset(sim, 0, sizeof(*sim));
    sim->vehicle = vehicle;
    sim->period_ms = period_ms;
    dev->ops = &s_sim_ops;
    dev->ctx = sim;
}
