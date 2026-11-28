/*
 * Software display controller: the hal_display layer model (two blended
 * layers, palettes, colour key, palette animation) implemented in software
 * on top of one RGB565 frame buffer that a scan-out engine shows.
 *
 * Used where the display hardware has no layers of its own:
 *   - ESP32-S3: the LCD_CAM RGB interface scans a frame buffer in PSRAM
 *     (hw/esp32s3/esp_rgb_panel.c is the backend);
 *   - PC simulator: an SDL window shows the frame buffer (hw/sim).
 * Both run exactly this code, so the simulator shows what the panel shows
 * (RGB565 colours included).
 *
 * How it stays cheap: nothing is redrawn every frame. Every change marks a
 * screen rectangle dirty and the dirty rectangles are composed once per
 * frame, right after the vertical blanking, inside wait_vsync():
 *   - layer_invalidate()  the area the CPU drew into (LVGL flush, gfx_*)
 *   - update_palette()    only where the changed palette entries are used:
 *                         the compositor keeps a bounding box per palette
 *                         index of a layer whose buffer it has scanned
 *   - configure / enable / set_buffer / set_palette / set_background:
 *                         the whole layer window or screen.
 *
 * Threading: every call except get_stats() must come from the one task
 * that draws (the UI task); there is no locking.
 */
#ifndef HW_SOFT_DISPLAY_H
#define HW_SOFT_DISPLAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "port/hal_display.h"
#include "port/panel_desc.h"
#include "port/status.h"

#define SOFT_DISPLAY_LAYERS       2u
#define SOFT_DISPLAY_PALETTE_SIZE 256u
#define SOFT_DISPLAY_MAX_WIDTH    1280u /* line buffer size, pixels */
#define SOFT_DISPLAY_DIRTY_MAX    24u   /* more dirty areas are merged */

/* The scan-out engine below the compositor. */
typedef struct {
    /*
     * Starts showing a frame buffer for `panel` and returns it: RGB565,
     * h_active x v_active pixels, rows without padding. The buffer must stay
     * valid until stop().
     */
    status_t (*start)(void *ctx, const panel_desc_t *panel, uint16_t **framebuffer);
    status_t (*stop)(void *ctx);
    /* Blocks until the next vertical blanking (STATUS_TIMEOUT after timeout_ms). */
    status_t (*wait_vsync)(void *ctx, uint32_t timeout_ms);
    /* frames, fifo_underruns, transfer_errors, pixel_clock_hz. */
    void     (*get_stats)(void *ctx, display_stats_t *stats);
    /*
     * Optional: the compositor has written this frame buffer area (e.g. for
     * a cache write-back when the scan-out DMA does not go through the cache).
     */
    void     (*written)(void *ctx, uint16_t x, uint16_t y, uint16_t width, uint16_t height);
    void     *ctx;
} soft_display_backend_t;

/* Screen rectangle, half-open: x0 <= x < x1, y0 <= y < y1. Empty when x0 >= x1. */
typedef struct {
    uint16_t x0;
    uint16_t y0;
    uint16_t x1;
    uint16_t y1;
} soft_rect_t;

typedef struct {
    bool                configured;
    bool                enabled;
    display_layer_cfg_t cfg;
    uint32_t            palette[SOFT_DISPLAY_PALETTE_SIZE];     /* 0x00RRGGBB */
    uint16_t            lut[SOFT_DISPLAY_PALETTE_SIZE];         /* palette as RGB565 */
    uint8_t             transparent[SOFT_DISPLAY_PALETTE_SIZE]; /* 1: entry matches the colour key */
    uint16_t            key565;                                  /* colour key of direct formats */
    /* Bounding box of every palette index in the buffer (screen coordinates). */
    bool                boxes_valid;
    soft_rect_t         boxes[SOFT_DISPLAY_PALETTE_SIZE];
} soft_layer_t;

/* Counters of the compositor itself (all wrap). */
typedef struct {
    uint32_t composed_pixels; /* frame buffer pixels redrawn since start */
    uint32_t composed_rects;
    uint32_t compose_us_max;  /* longest compose step since the last reset */
} soft_display_counters_t;

typedef struct {
    const soft_display_backend_t *backend;
    const panel_desc_t           *panel;
    uint16_t                     *fb;
    uint16_t                      width;
    uint16_t                      height;
    bool                          ready;
    uint16_t                      background; /* RGB565 */
    soft_layer_t                  layers[SOFT_DISPLAY_LAYERS];
    soft_rect_t                   dirty[SOFT_DISPLAY_DIRTY_MAX];
    size_t                        dirty_count;
    soft_display_counters_t       counters;
    uint16_t                      line[SOFT_DISPLAY_MAX_WIDTH];
} soft_display_t;

/*
 * Prepares `sd` (caller-owned, ~10 KB: place it in fast RAM) and fills
 * *dev so that hal_display_*(dev, ...) talks to it. Nothing is started
 * until hal_display_init().
 */
void soft_display_create(soft_display_t *sd, const soft_display_backend_t *backend,
                         hal_display_t *dev);

/* Composes every dirty area now (wait_vsync() does this by itself). */
void soft_display_compose(soft_display_t *sd);

/* Counters; compose_us_max is reset by every call. Safe from any task. */
void soft_display_get_counters(soft_display_t *sd, soft_display_counters_t *counters);

/* Colour helpers, also used by backends and tests. */
static inline uint16_t soft_display_rgb565(uint32_t rgb)
{
    return (uint16_t)((((rgb >> 19) & 0x1Fu) << 11) | (((rgb >> 10) & 0x3Fu) << 5) |
                      ((rgb >> 3) & 0x1Fu));
}

static inline uint32_t soft_display_rgb888(uint16_t c)
{
    uint32_t r = (c >> 11) & 0x1Fu;
    uint32_t g = (c >> 5) & 0x3Fu;
    uint32_t b = c & 0x1Fu;

    return (((r << 3) | (r >> 2)) << 16) | (((g << 2) | (g >> 4)) << 8) | ((b << 3) | (b >> 2));
}

#endif /* HW_SOFT_DISPLAY_H */
