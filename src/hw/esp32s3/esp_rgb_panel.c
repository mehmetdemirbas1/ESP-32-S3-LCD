#include "hw/esp_rgb_panel.h"

#include <stdbool.h>
#include <string.h>

#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "hw/soft_display.h"

static const char *TAG = "rgb_panel";

typedef struct {
    esp_rgb_panel_config_t cfg;
    esp_lcd_panel_handle_t panel;
    SemaphoreHandle_t      vsync_sem;
    StaticSemaphore_t      vsync_sem_mem;
    volatile uint32_t      frames;
    uint32_t               pclk_hz;
} rgb_panel_t;

static rgb_panel_t    s_rgb;
static soft_display_t s_soft; /* ~10 KB, internal RAM (.bss) */

/* --- Interrupt context ------------------------------------------------------- */

static bool IRAM_ATTR on_vsync(esp_lcd_panel_handle_t panel,
                               const esp_lcd_rgb_panel_event_data_t *edata, void *user_ctx)
{
    rgb_panel_t *rgb = user_ctx;
    BaseType_t   woken = pdFALSE;

    (void)panel;
    (void)edata;
    rgb->frames++;
    (void)xSemaphoreGiveFromISR(rgb->vsync_sem, &woken);
    return woken == pdTRUE;
}

/* --- Helpers -------------------------------------------------------------------- */

static void delay_ms(uint32_t ms)
{
    if (ms != 0u) {
        vTaskDelay(pdMS_TO_TICKS(ms) ? pdMS_TO_TICKS(ms) : 1);
    }
}

/* Largest number of lines <= wanted that divides v_active (the driver needs it). */
static uint32_t bounce_lines_for(uint32_t wanted, uint32_t v_active)
{
    for (uint32_t lines = wanted; lines > 0u; lines--) {
        if (v_active % lines == 0u) {
            return lines;
        }
    }
    return 0;
}

static status_t panel_reset(const rgb_panel_t *rgb, const panel_desc_t *panel)
{
    gpio_config_t io = {
        .pin_bit_mask = 1ULL << rgb->cfg.reset_gpio,
        .mode         = GPIO_MODE_OUTPUT,
    };

    if (rgb->cfg.reset_gpio < 0) {
        return STATUS_OK;
    }
    if (gpio_config(&io) != ESP_OK) {
        return STATUS_ERROR;
    }
    /* RES is active low; the board also has a pull-up on it. */
    (void)gpio_set_level(rgb->cfg.reset_gpio, 0);
    delay_ms(panel->power_seq.reset_pulse_ms ? panel->power_seq.reset_pulse_ms : 1u);
    (void)gpio_set_level(rgb->cfg.reset_gpio, 1);
    delay_ms(panel->power_seq.reset_to_signals_ms);
    return STATUS_OK;
}

/* --- soft_display backend --------------------------------------------------------- */

static status_t backend_start(void *ctx, const panel_desc_t *panel, uint16_t **framebuffer)
{
    rgb_panel_t                         *rgb = ctx;
    const panel_timing_t                *t = &panel->timing;
    esp_lcd_rgb_panel_config_t           pc = {0};
    esp_lcd_rgb_panel_event_callbacks_t  cbs = { .on_vsync = on_vsync };
    void                                *fb = NULL;
    uint32_t                             lines;
    status_t                             st;
    esp_err_t                            err;

    if (rgb->panel != NULL) {
        return STATUS_BUSY;
    }
    if (panel->bits_per_channel < 5u) {
        return STATUS_NOT_SUPPORTED;
    }
    if (rgb->vsync_sem == NULL) {
        rgb->vsync_sem = xSemaphoreCreateBinaryStatic(&rgb->vsync_sem_mem);
    }

    st = panel_reset(rgb, panel);
    if (st != STATUS_OK) {
        return st;
    }

    rgb->pclk_hz = (rgb->cfg.pclk_hz != 0u) ? rgb->cfg.pclk_hz : t->pixel_clock_typ_hz;
    lines = bounce_lines_for(rgb->cfg.bounce_lines, t->v_active);

    pc.clk_src                    = LCD_CLK_SRC_DEFAULT;
    pc.timings.pclk_hz            = rgb->pclk_hz;
    pc.timings.h_res              = t->h_active;
    pc.timings.v_res              = t->v_active;
    pc.timings.hsync_pulse_width  = t->h_sync;
    pc.timings.hsync_back_porch   = t->h_back_porch;
    pc.timings.hsync_front_porch  = t->h_front_porch;
    pc.timings.vsync_pulse_width  = t->v_sync;
    pc.timings.vsync_back_porch   = t->v_back_porch;
    pc.timings.vsync_front_porch  = t->v_front_porch;
    /* Idle level = the opposite of the active level. */
    pc.timings.flags.hsync_idle_low  = t->hsync_active_high ? 1u : 0u;
    pc.timings.flags.vsync_idle_low  = t->vsync_active_high ? 1u : 0u;
    pc.timings.flags.de_idle_high    = t->de_active_high ? 0u : 1u;
    /* The panel samples on one edge: change the data on the other one. */
    pc.timings.flags.pclk_active_neg =
        (rgb->cfg.pclk_active_neg >= 0) ? (uint32_t)rgb->cfg.pclk_active_neg
                                        : (t->data_valid_on_rising_edge ? 1u : 0u);
    pc.data_width            = ESP_RGB_PANEL_DATA_LINES;
    pc.in_color_format       = LCD_COLOR_FMT_RGB565;
    pc.num_fbs               = 1;
    pc.bounce_buffer_size_px = (size_t)lines * t->h_active;
    pc.dma_burst_size        = 64;
    pc.hsync_gpio_num        = rgb->cfg.hsync_gpio;
    pc.vsync_gpio_num        = rgb->cfg.vsync_gpio;
    pc.de_gpio_num           = rgb->cfg.de_gpio;
    pc.pclk_gpio_num         = rgb->cfg.pclk_gpio;
    pc.disp_gpio_num         = GPIO_NUM_NC;
    for (int i = 0; i < ESP_RGB_PANEL_DATA_LINES; i++) {
        pc.data_gpio_nums[i] = rgb->cfg.data_gpio[i];
    }
    pc.flags.fb_in_psram = 1;

    err = esp_lcd_new_rgb_panel(&pc, &rgb->panel);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_lcd_new_rgb_panel: %s", esp_err_to_name(err));
        rgb->panel = NULL;
        return (err == ESP_ERR_NO_MEM) ? STATUS_NO_MEMORY : STATUS_ERROR;
    }
    err = esp_lcd_rgb_panel_register_event_callbacks(rgb->panel, &cbs, rgb);
    if (err == ESP_OK) {
        err = esp_lcd_panel_reset(rgb->panel);
    }
    if (err == ESP_OK) {
        err = esp_lcd_panel_init(rgb->panel); /* starts the scan-out */
    }
    if (err == ESP_OK) {
        err = esp_lcd_rgb_panel_get_frame_buffer(rgb->panel, 1, &fb);
    }
    if (err != ESP_OK || fb == NULL) {
        ESP_LOGE(TAG, "panel start: %s", esp_err_to_name(err));
        (void)esp_lcd_panel_del(rgb->panel);
        rgb->panel = NULL;
        return STATUS_ERROR;
    }
    ESP_LOGI(TAG, "%ux%u, pclk %lu Hz, data on %s edge, bounce %lu lines, fb %p",
             (unsigned)t->h_active, (unsigned)t->v_active, (unsigned long)rgb->pclk_hz,
             pc.timings.flags.pclk_active_neg ? "falling" : "rising", (unsigned long)lines, fb);

    rgb->frames = 0;
    *framebuffer = fb;
    return STATUS_OK;
}

static status_t backend_stop(void *ctx)
{
    rgb_panel_t *rgb = ctx;

    if (rgb->panel == NULL) {
        return STATUS_NOT_READY;
    }
    (void)esp_lcd_panel_del(rgb->panel);
    rgb->panel = NULL;
    if (rgb->cfg.reset_gpio >= 0) {
        (void)gpio_set_level(rgb->cfg.reset_gpio, 0); /* hold the panel in reset */
    }
    return STATUS_OK;
}

static status_t backend_wait_vsync(void *ctx, uint32_t timeout_ms)
{
    rgb_panel_t *rgb = ctx;
    TickType_t   ticks = pdMS_TO_TICKS(timeout_ms);

    (void)xSemaphoreTake(rgb->vsync_sem, 0); /* drop a stale event: wait for the next frame */
    return (xSemaphoreTake(rgb->vsync_sem, ticks ? ticks : 1) == pdTRUE) ? STATUS_OK
                                                                         : STATUS_TIMEOUT;
}

static void backend_get_stats(void *ctx, display_stats_t *stats)
{
    rgb_panel_t *rgb = ctx;

    stats->frames         = rgb->frames;
    stats->pixel_clock_hz = rgb->pclk_hz;
    /* esp_lcd does not report FIFO underruns; they show as a shifted picture. */
}

static const soft_display_backend_t s_backend = {
    .start      = backend_start,
    .stop       = backend_stop,
    .wait_vsync = backend_wait_vsync,
    .get_stats  = backend_get_stats,
    /*
     * No cache write-back needed: with bounce buffers the frame buffer is
     * read by the CPU (through the cache) into internal RAM, not by DMA.
     */
    .written    = NULL,
    .ctx        = &s_rgb,
};

status_t esp_rgb_panel_create(const esp_rgb_panel_config_t *cfg, hal_display_t *dev)
{
    if (cfg == NULL || dev == NULL) {
        return STATUS_INVALID_ARG;
    }
    if (cfg->bounce_lines == 0u) {
        return STATUS_NOT_SUPPORTED; /* would need a cache write-back per composed area */
    }
    memset(&s_rgb, 0, sizeof(s_rgb));
    s_rgb.cfg = *cfg;
    soft_display_create(&s_soft, &s_backend, dev);
    return STATUS_OK;
}
