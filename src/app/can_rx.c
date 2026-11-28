#include "can_rx.h"

#include <stdbool.h>
#include <stddef.h>

#include "app_config.h"
#include "port/osal.h"
#include "lib/can_decode.h"
#include "lib/can_log.h"
#include "lib/can_source.h"
#include "lib/log.h"
#include "vehicles/vehicles.h"

#define TAG "can"

#define RECEIVE_TIMEOUT_MS 1000u

#if APP_CAN_SOURCE == APP_CAN_SOURCE_REPLAY
/* Generated from APP_CAN_REPLAY_LOG by tools/can_log2c.py (src/app/CMakeLists.txt). */
extern const can_frame_t g_can_replay_log[];
extern const size_t      g_can_replay_log_count;
#endif

static const vehicle_def_t *const s_vehicle = &APP_VEHICLE;

static const board_t *s_board;
/* The running source; NULL until it has started (read by the monitor task). */
static hal_can_t *volatile s_can;

#if APP_CAN_LOG
static osal_queue_t s_log_queue;
#endif
static volatile uint32_t s_log_dropped; /* frame log: queue full or console too slow */

/* Values of the previous report, to turn totals into rates. */
static uint32_t s_prev_rx_frames;

static const char *source_name(void)
{
#if APP_CAN_SOURCE == APP_CAN_SOURCE_SIM
    return "frame generator";
#elif APP_CAN_SOURCE == APP_CAN_SOURCE_REPLAY
    return "log replay (Flash)";
#else
    return "board CAN controller";
#endif
}

static hal_can_t *source_open(void)
{
#if APP_CAN_SOURCE == APP_CAN_SOURCE_SIM
    static can_sim_t s_sim;
    static hal_can_t s_dev;

    can_sim_create(&s_sim, s_vehicle, APP_CAN_SIM_PERIOD_MS, &s_dev);
    return &s_dev;
#elif APP_CAN_SOURCE == APP_CAN_SOURCE_REPLAY
    static can_replay_t s_replay;
    static hal_can_t    s_dev;

    can_replay_create(&s_replay, g_can_replay_log, g_can_replay_log_count, true, &s_dev);
    return &s_dev;
#else
    return s_board->can;
#endif
}

static const char *bus_state_name(can_bus_state_t state)
{
    switch (state) {
    case CAN_BUS_ERROR_ACTIVE:  return "active";
    case CAN_BUS_ERROR_WARNING: return "warning";
    case CAN_BUS_ERROR_PASSIVE: return "passive";
    case CAN_BUS_OFF:           return "bus-off";
    default:                    return "?";
    }
}

static void can_rx_task(void *arg)
{
    can_config_t cfg = { .bitrate = APP_CAN_BITRATE, .mode = CAN_MODE_LISTEN_ONLY };
    can_frame_t  frame;
    hal_can_t   *can;
    status_t     st;

    (void)arg;
    if (cfg.bitrate == 0u) {
        cfg.bitrate = s_vehicle->bitrate;
    }

    can = source_open();
    st = hal_can_init(can, &cfg);
    if (st == STATUS_OK) {
        st = hal_can_start(can);
    }
    if (st != STATUS_OK) {
        LOG_W(TAG, "%s not started: %s", source_name(), status_str(st));
        for (;;) {
            osal_delay_ms(1000);
        }
    }
    s_can = can;
    LOG_I(TAG, "%s, %lu bit/s, listen-only, vehicle table: %s (%lu signals)", source_name(),
          (unsigned long)cfg.bitrate, s_vehicle->name, (unsigned long)s_vehicle->signal_count);

    for (;;) {
        if (hal_can_receive(can, &frame, RECEIVE_TIMEOUT_MS) != STATUS_OK) {
            continue;
        }
        (void)can_decode_frame(s_vehicle, &frame);
#if APP_CAN_LOG
        if (osal_queue_send(s_log_queue, &frame, 0) != STATUS_OK) {
            s_log_dropped++;
        }
#endif
    }
}

#if APP_CAN_LOG
static void can_log_task(void *arg)
{
    can_frame_t frame;
    char        line[CAN_LOG_LINE_MAX];

    (void)arg;
    for (;;) {
        size_t len;

        if (osal_queue_receive(s_log_queue, &frame, OSAL_WAIT_FOREVER) != STATUS_OK) {
            continue;
        }
        len = can_log_format(&frame, APP_CAN_LOG_IFACE, line, sizeof(line));
        if (len != 0u && log_raw(line, len) != STATUS_OK) {
            s_log_dropped++;
        }
    }
}
#endif

status_t can_rx_init(const board_t *board)
{
    size_t   bad = 0;
    status_t st;

    s_board = board;
    vehicle_data_init();

    if (can_decode_check(s_vehicle, &bad) != STATUS_OK) {
        /* A broken table would decode garbage: refuse to run the CAN side at all. */
        LOG_E(TAG, "vehicle table %s: entry %lu is invalid", s_vehicle->name, (unsigned long)bad);
        return STATUS_OK;
    }

#if APP_CAN_LOG
    st = osal_queue_create(&s_log_queue, sizeof(can_frame_t), APP_CAN_LOG_QUEUE_LENGTH);
    if (st == STATUS_OK) {
        st = osal_task_create(NULL, "can_log", can_log_task, NULL, APP_CAN_LOG_TASK_STACK_BYTES,
                              APP_CAN_LOG_TASK_PRIO);
    }
    if (st != STATUS_OK) {
        return st;
    }
#endif
    st = osal_task_create(NULL, "can_rx", can_rx_task, NULL, APP_CAN_RX_TASK_STACK_BYTES,
                          APP_CAN_RX_TASK_PRIO);
    return st;
}

void can_rx_report(uint32_t elapsed_ms)
{
    hal_can_t   *can = s_can;
    can_status_t st;
    uint32_t     rate;

    if (can == NULL || elapsed_ms == 0u || hal_can_get_status(can, &st) != STATUS_OK) {
        return;
    }
    rate = (uint32_t)(((uint64_t)(st.rx_frames - s_prev_rx_frames) * 1000u) / elapsed_ms);
    s_prev_rx_frames = st.rx_frames;
    LOG_I(TAG, "rx %lu frames/s (total %lu) overrun=%lu bus=%s tec=%u rec=%u bus_off=%lu "
          "log_dropped=%lu",
          (unsigned long)rate, (unsigned long)st.rx_frames, (unsigned long)st.rx_overruns,
          bus_state_name(st.state), (unsigned)st.tx_error_count, (unsigned)st.rx_error_count,
          (unsigned long)st.bus_off_events, (unsigned long)s_log_dropped);
}
