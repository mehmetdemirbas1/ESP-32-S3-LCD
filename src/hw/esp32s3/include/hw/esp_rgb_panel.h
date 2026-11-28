/*
 * ESP32-S3 parallel RGB display (LCD_CAM peripheral through ESP-IDF's
 * esp_lcd RGB panel driver) as a hal_display device.
 *
 * The LCD_CAM peripheral has no layers or palettes: it scans one RGB565
 * frame buffer (in PSRAM). The layer model of hal_display is provided by
 * the software compositor (hw/soft_display.h); this driver is its backend:
 * panel reset, scan-out, vsync and statistics.
 *
 * Pins and clock come from the board (src/port/<board>/board_pins.h,
 * board_config.h); nothing board-specific is hard-coded here.
 */
#ifndef HW_ESP_RGB_PANEL_H
#define HW_ESP_RGB_PANEL_H

#include <stdint.h>

#include "port/hal_display.h"
#include "port/status.h"

#define ESP_RGB_PANEL_DATA_LINES 16 /* RGB565: B0..B4, G0..G5, R0..R4 */

typedef struct {
    int      pclk_gpio;
    int      hsync_gpio;
    int      vsync_gpio;
    int      de_gpio;
    int      reset_gpio;                            /* panel RES (active low); -1: none */
    int      data_gpio[ESP_RGB_PANEL_DATA_LINES];   /* DATA0 (B0) .. DATA15 (R4) */
    /* Pixel clock in Hz; 0 = the panel's typical value. */
    uint32_t pclk_hz;
    /*
     * Data edge: -1 = from the panel description (data_valid_on_rising_edge),
     * 0 = data changes on the rising edge, 1 = on the falling edge.
     */
    int      pclk_active_neg;
    /*
     * Lines per bounce buffer (two of them, internal RAM, DMA reads these
     * instead of PSRAM). 0 = no bounce buffers. Must divide v_active; the
     * driver picks the nearest smaller divisor otherwise.
     */
    uint32_t bounce_lines;
} esp_rgb_panel_config_t;

/*
 * Fills *dev. The configuration is copied; nothing touches the hardware
 * until hal_display_init().
 */
status_t esp_rgb_panel_create(const esp_rgb_panel_config_t *cfg, hal_display_t *dev);

#endif /* HW_ESP_RGB_PANEL_H */
