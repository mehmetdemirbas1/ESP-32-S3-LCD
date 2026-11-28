/*
 * Application start-up and tasks.
 *
 *   ui       brings the display up, then redraws the screen once per frame
 *   monitor  every few seconds logs frame rate, display errors, drawing
 *            time, CPU load, LVGL memory, CAN reception, stack head-room
 *            of every task and the RTOS heap
 *   can_rx, can_log  vehicle bus (can_rx.c)
 *
 * Task plan: doc/rtos.md.
 */
#include "app/app.h"

#include <stddef.h>

#include "app_config.h"
#include "bringup/display_test.h"
#include "bringup/gauge_demo.h"
#include "bringup/layer_demo.h"
#include "can_rx.h"
#include "ui/cluster_screen.h"
#include "port/assert.h"
#include "port/hal_time.h"
#include "port/osal.h"
#include "lib/log.h"
#include "lib/ui_core.h"
#include "screen.h"

#define TAG "app"

#define VSYNC_TIMEOUT_MS  100u
#define MONITOR_TASKS_MAX 20u

#if APP_SCREEN == APP_SCREEN_CLUSTER
#define ACTIVE_SCREEN g_screen_cluster
#elif APP_SCREEN == APP_SCREEN_GAUGE_DEMO
#define ACTIVE_SCREEN g_screen_gauge_demo
#elif APP_SCREEN == APP_SCREEN_LAYER_DEMO
#define ACTIVE_SCREEN g_screen_layer_demo
#else
#define ACTIVE_SCREEN g_screen_display_test
#endif

static const board_t *s_board;

/* Written by the ui task, read (and reset) by the monitor task. */
static volatile uint32_t s_draw_us_max;
static volatile uint32_t s_vsync_timeouts;

static void on_assert(const char *file, int line, const char *expr)
{
    log_panic();
    LOG_E(TAG, "ASSERT %s:%d: %s", file, line, expr);
}

static status_t display_start(const board_t *board)
{
    const panel_desc_t *panel = board->panel;
    display_stats_t     stats;
    status_t            st;

    if (panel == NULL) {
        return STATUS_NOT_SUPPORTED;
    }

    st = hal_display_init(board->display, panel);
    if (st != STATUS_OK) {
        return st;
    }
    (void)hal_display_set_background(board->display, 0x000000u);

    if (hal_display_get_stats(board->display, &stats) == STATUS_OK) {
        uint32_t refresh_mhz = panel_refresh_mhz(panel, stats.pixel_clock_hz);

        LOG_I(TAG, "display: %s %ux%u, pixel clock %lu Hz, refresh %lu.%02lu Hz",
              panel->name, (unsigned)panel->timing.h_active, (unsigned)panel->timing.v_active,
              (unsigned long)stats.pixel_clock_hz, (unsigned long)(refresh_mhz / 1000u),
              (unsigned long)((refresh_mhz % 1000u) / 10u));
        if (panel->timing.pixel_clock_min_hz != 0u &&
            stats.pixel_clock_hz < panel->timing.pixel_clock_min_hz) {
            LOG_W(TAG, "pixel clock is below the panel minimum (%lu Hz): bring-up setting",
                  (unsigned long)panel->timing.pixel_clock_min_hz);
        }
    }

    /* Backlight goes on only after the panel receives stable video. */
    hal_delay_ms(panel->power_seq.signals_to_backlight_ms);
    st = hal_backlight_init(board->backlight);
    if (st == STATUS_OK) {
        (void)hal_backlight_set_brightness(board->backlight, 100);
        (void)hal_backlight_set_enabled(board->backlight, true);
    } else if (st == STATUS_NOT_SUPPORTED) {
        LOG_I(TAG, "backlight: not controlled by this board (always on)");
    } else {
        LOG_W(TAG, "backlight not started: %s", status_str(st));
    }

    return STATUS_OK;
}

static void ui_task(void *arg)
{
    const app_screen_t *screen = &ACTIVE_SCREEN;
    status_t            st;

    (void)arg;

    st = display_start(s_board);
    if (st == STATUS_OK) {
        st = screen->start(s_board);
        if (st == STATUS_OK) {
            LOG_I(TAG, "screen: %s", screen->name);
        } else {
            LOG_E(TAG, "screen %s not started: %s", screen->name, status_str(st));
        }
    } else {
        LOG_W(TAG, "display not started: %s", status_str(st));
    }
    if (st != STATUS_OK) {
        for (;;) {
            osal_delay_ms(1000);
        }
    }

    for (;;) {
        uint64_t start_us;
        uint32_t draw_us;

        if (hal_display_wait_vsync(s_board->display, VSYNC_TIMEOUT_MS) != STATUS_OK) {
            s_vsync_timeouts++; /* keep drawing at the timeout rate */
        }

        start_us = hal_time_us();
        screen->frame();
        draw_us = (uint32_t)(hal_time_us() - start_us);
        if (draw_us > s_draw_us_max) {
            s_draw_us_max = draw_us;
        }
    }
}

/* Values of the previous report, to turn running totals into rates. */
typedef struct {
    uint32_t frames;
    uint32_t idle_us;
    uint32_t flush_count;
    uint32_t flush_pixels;
    uint32_t composed_pixels;
} monitor_prev_t;

static void monitor_report(uint32_t elapsed_ms, monitor_prev_t *prev)
{
    osal_task_info_t tasks[MONITOR_TASKS_MAX];
    osal_mem_info_t  mem;
    display_stats_t  stats;
    ui_core_stats_t  ui;
    size_t           count;
    uint32_t         idle_us = osal_idle_time_us();
    uint32_t         idle_x10 = (uint32_t)(((uint64_t)(idle_us - prev->idle_us)) / elapsed_ms);
    uint32_t         load_x10 = (idle_x10 < 1000u) ? (1000u - idle_x10) : 0u;

    prev->idle_us = idle_us;

    if (hal_display_get_stats(s_board->display, &stats) == STATUS_OK) {
        uint32_t fps_x10 = ((stats.frames - prev->frames) * 10000u) / elapsed_ms;
        uint32_t draw_us = s_draw_us_max;

        s_draw_us_max = 0;
        prev->frames = stats.frames;
        LOG_I(TAG, "display: fps=%lu.%lu underrun=%lu xfer_err=%lu vsync_timeout=%lu draw_max=%lu us",
              (unsigned long)(fps_x10 / 10u), (unsigned long)(fps_x10 % 10u),
              (unsigned long)stats.fifo_underruns, (unsigned long)stats.transfer_errors,
              (unsigned long)s_vsync_timeouts, (unsigned long)draw_us);
        if (stats.composed_pixels != 0u) { /* software compositor (hw/soft_display.h) */
            uint32_t px = stats.composed_pixels - prev->composed_pixels;

            prev->composed_pixels = stats.composed_pixels;
            LOG_I(TAG, "compose: %lu px/s, longest %lu us",
                  (unsigned long)(((uint64_t)px * 1000u) / elapsed_ms),
                  (unsigned long)stats.compose_us_max);
        }
    }
    if (idle_us != 0u) { /* 0: the port cannot measure it (PC simulator) */
        LOG_I(TAG, "cpu load: %lu.%lu %%", (unsigned long)(load_x10 / 10u),
              (unsigned long)(load_x10 % 10u));
    }

    ui_core_get_stats(&ui);
    if (ui.pool_bytes != 0u) {
        uint32_t flushes = ui.flush_count - prev->flush_count;
        uint32_t pixels = ui.flush_pixels - prev->flush_pixels;

        prev->flush_count = ui.flush_count;
        prev->flush_pixels = ui.flush_pixels;
        LOG_I(TAG, "lvgl: pool %lu of %lu B used (max %lu), %lu areas / %lu px per s",
              (unsigned long)ui.pool_used_bytes, (unsigned long)ui.pool_bytes,
              (unsigned long)ui.pool_used_max_bytes,
              (unsigned long)((flushes * 1000u) / elapsed_ms),
              (unsigned long)(((uint64_t)pixels * 1000u) / elapsed_ms));
    }

    can_rx_report(elapsed_ms);

    count = osal_task_list(tasks, MONITOR_TASKS_MAX);
    for (size_t i = 0; i < count; i++) {
        LOG_I(TAG, "task %-8s stack free min %lu B", tasks[i].name,
              (unsigned long)tasks[i].stack_free_min_bytes);
    }

    osal_mem_info(&mem);
    if (mem.heap_bytes != 0u) {
        LOG_I(TAG, "rtos heap: %lu of %lu B free", (unsigned long)mem.heap_free_bytes,
              (unsigned long)mem.heap_bytes);
    }
}

static void monitor_task(void *arg)
{
    uint32_t       last_wake_ms = hal_time_ms();
    uint32_t       last_report_ms = last_wake_ms;
    monitor_prev_t prev = {0};

    (void)arg;
    for (;;) {
        uint32_t now;

        osal_delay_until_ms(&last_wake_ms, APP_MONITOR_PERIOD_MS);
        now = hal_time_ms();
        monitor_report(now - last_report_ms, &prev);
        last_report_ms = now;
    }
}

/*
 * Runs before osal_start(). Only creates things: the tasks created here do
 * not run until osal_start() (port/osal.h), and nothing here may wait for
 * one of them.
 */
status_t app_init(const board_t *board)
{
    status_t st;

    if (board == NULL) {
        return STATUS_INVALID_ARG;
    }
    s_board = board;

    (void)hal_serial_init(board->console, APP_CONSOLE_BAUDRATE);
    log_init(board->console, LOG_LEVEL_INFO);
    assert_set_hook(on_assert);
    LOG_I(TAG, "board: %s", board->name);

    st = osal_task_create(NULL, "ui", ui_task, NULL, APP_UI_TASK_STACK_BYTES, APP_UI_TASK_PRIO);
    if (st == STATUS_OK) {
        st = osal_task_create(NULL, "monitor", monitor_task, NULL, APP_MONITOR_TASK_STACK_BYTES,
                              APP_MONITOR_TASK_PRIO);
    }
    if (st == STATUS_OK) {
        st = can_rx_init(board);
    }
    if (st != STATUS_OK) {
        LOG_E(TAG, "task creation failed: %s", status_str(st));
    }
    return st;
}
