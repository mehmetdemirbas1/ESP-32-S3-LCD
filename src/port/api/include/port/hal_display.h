/*
 * Display controller interface: a scan-out engine with a small number of
 * blended layers, each reading pixels from a caller-owned buffer.
 * Layer 0 is the bottom layer.
 *
 * The layers may be blended by hardware while scanning (LTDC) or by a
 * software compositor that keeps a frame buffer (ESP32-S3, PC simulator:
 * hw/soft_display.h). For the second kind the controller must be told
 * which pixels of a RAM layer the CPU changed: layer_invalidate().
 * Calling it is always correct; hardware blenders ignore it.
 */
#ifndef DRIVER_HAL_DISPLAY_H
#define DRIVER_HAL_DISPLAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "port/panel_desc.h"
#include "port/status.h"

typedef enum {
    DISPLAY_PIXFMT_L8 = 0,   /* 8-bit palette index */
    DISPLAY_PIXFMT_AL44,     /* 4-bit alpha + 4-bit palette index */
    DISPLAY_PIXFMT_RGB565,
    DISPLAY_PIXFMT_RGB888,
    DISPLAY_PIXFMT_ARGB8888,
    DISPLAY_PIXFMT_COUNT
} display_pixfmt_t;

static inline uint8_t display_pixfmt_bytes(display_pixfmt_t fmt)
{
    switch (fmt) {
    case DISPLAY_PIXFMT_L8:
    case DISPLAY_PIXFMT_AL44:     return 1;
    case DISPLAY_PIXFMT_RGB565:   return 2;
    case DISPLAY_PIXFMT_RGB888:   return 3;
    case DISPLAY_PIXFMT_ARGB8888: return 4;
    default:                      return 0;
    }
}

typedef struct {
    uint8_t  layer_count;
    uint32_t pixfmt_mask;       /* bit n set = display_pixfmt_t n supported */
    bool     palette;           /* per-layer colour lookup table */
    bool     color_key;
    bool     vsync_wait;
} display_caps_t;

typedef struct {
    display_pixfmt_t format;
    /*
     * width * height * bytes-per-pixel, no row padding. May be read-only
     * memory. A buffer the application draws into must come from
     * board_t.framebuffer (memory the controller can scan without caching issues).
     */
    const void      *buffer;
    uint16_t         x;         /* window position inside the active area */
    uint16_t         y;
    uint16_t         width;
    uint16_t         height;
    uint8_t          alpha;     /* constant layer alpha, 255 = opaque */
    bool             color_key_enable;
    /*
     * 0x00RRGGBB; matching pixels show the layer below. With a palette
     * format, controllers differ on comparing before or after the lookup:
     * key on index 0 with palette[0] = key = 0x000000 and keep every other
     * palette entry different from 0x000000; that works either way.
     */
    uint32_t         color_key_rgb;
} display_layer_cfg_t;

typedef struct {
    uint32_t frames;
    uint32_t fifo_underruns;
    uint32_t transfer_errors;
    uint32_t pixel_clock_hz; /* clock actually generated; may differ from the panel's typical value */
    /* Software compositor only (hw/soft_display.h); 0 on a hardware layer controller. */
    uint32_t composed_pixels; /* frame buffer pixels redrawn since start (wraps) */
    uint32_t compose_us_max;  /* longest compose step since the previous get_stats() */
} display_stats_t;

typedef struct {
    status_t (*init)(void *ctx, const panel_desc_t *panel);
    status_t (*deinit)(void *ctx);
    status_t (*get_caps)(void *ctx, display_caps_t *caps);
    status_t (*set_background)(void *ctx, uint32_t rgb);
    /* Does not change whether the layer is shown; use layer_enable for that. */
    status_t (*layer_configure)(void *ctx, uint8_t layer, const display_layer_cfg_t *cfg);
    status_t (*layer_enable)(void *ctx, uint8_t layer, bool enable);
    /* colors: 0x00RRGGBB entries, index 0 first. Call after layer_configure (the format decides the mapping). */
    status_t (*layer_set_palette)(void *ctx, uint8_t layer, const uint32_t *colors, uint16_t count);
    /*
     * Changes entries first .. first + count - 1 of a palette while the layer
     * is shown (palette animation). Takes effect at the next vertical
     * blanking, so no frame shows half old, half new colours; several calls
     * before that blanking add up. Call after layer_set_palette.
     */
    status_t (*layer_update_palette)(void *ctx, uint8_t layer, uint16_t first,
                                     const uint32_t *colors, uint16_t count);
    /* Takes effect at the next vertical blanking. */
    status_t (*layer_set_buffer)(void *ctx, uint8_t layer, const void *buffer);
    /*
     * Blocks until the scan-out next passes the sync line. From a task the
     * caller sleeps; without a running RTOS it polls.
     */
    status_t (*wait_vsync)(void *ctx, uint32_t timeout_ms);
    /*
     * Line of the active area (0 .. v_active) whose start ends wait_vsync().
     * Default v_active: start of the vertical blanking. Set it to the bottom
     * edge of the window being redrawn to get the longest tear-free drawing time.
     */
    status_t (*set_sync_line)(void *ctx, uint16_t line);
    status_t (*get_stats)(void *ctx, display_stats_t *stats);
    /*
     * The CPU changed the pixels of `layer` in the rectangle (x, y, width,
     * height), given in the layer's own buffer coordinates (0, 0 = first
     * pixel of the buffer). A software compositor redraws that area at the
     * next vertical blanking, i.e. when the drawing task next returns from
     * wait_vsync(). Parts outside the layer are ignored.
     */
    status_t (*layer_invalidate)(void *ctx, uint8_t layer, uint16_t x, uint16_t y,
                                 uint16_t width, uint16_t height);
} hal_display_ops_t;

typedef struct {
    const hal_display_ops_t *ops;
    void                    *ctx;
} hal_display_t;

#define HAL_DISPLAY_CALL_(dev, fn, ...) \
    (((dev) != NULL && (dev)->ops != NULL && (dev)->ops->fn != NULL) \
         ? (dev)->ops->fn((dev)->ctx, ##__VA_ARGS__) \
         : STATUS_NOT_SUPPORTED)

static inline status_t hal_display_init(hal_display_t *d, const panel_desc_t *panel)
{ return HAL_DISPLAY_CALL_(d, init, panel); }

static inline status_t hal_display_deinit(hal_display_t *d)
{ return HAL_DISPLAY_CALL_(d, deinit); }

static inline status_t hal_display_get_caps(hal_display_t *d, display_caps_t *caps)
{ return HAL_DISPLAY_CALL_(d, get_caps, caps); }

static inline status_t hal_display_set_background(hal_display_t *d, uint32_t rgb)
{ return HAL_DISPLAY_CALL_(d, set_background, rgb); }

static inline status_t hal_display_layer_configure(hal_display_t *d, uint8_t layer,
                                                   const display_layer_cfg_t *cfg)
{ return HAL_DISPLAY_CALL_(d, layer_configure, layer, cfg); }

static inline status_t hal_display_layer_enable(hal_display_t *d, uint8_t layer, bool enable)
{ return HAL_DISPLAY_CALL_(d, layer_enable, layer, enable); }

static inline status_t hal_display_layer_set_palette(hal_display_t *d, uint8_t layer,
                                                     const uint32_t *colors, uint16_t count)
{ return HAL_DISPLAY_CALL_(d, layer_set_palette, layer, colors, count); }

static inline status_t hal_display_layer_update_palette(hal_display_t *d, uint8_t layer,
                                                        uint16_t first, const uint32_t *colors,
                                                        uint16_t count)
{ return HAL_DISPLAY_CALL_(d, layer_update_palette, layer, first, colors, count); }

static inline status_t hal_display_layer_set_buffer(hal_display_t *d, uint8_t layer,
                                                    const void *buffer)
{ return HAL_DISPLAY_CALL_(d, layer_set_buffer, layer, buffer); }

static inline status_t hal_display_wait_vsync(hal_display_t *d, uint32_t timeout_ms)
{ return HAL_DISPLAY_CALL_(d, wait_vsync, timeout_ms); }

static inline status_t hal_display_set_sync_line(hal_display_t *d, uint16_t line)
{ return HAL_DISPLAY_CALL_(d, set_sync_line, line); }

static inline status_t hal_display_get_stats(hal_display_t *d, display_stats_t *stats)
{ return HAL_DISPLAY_CALL_(d, get_stats, stats); }

static inline status_t hal_display_layer_invalidate(hal_display_t *d, uint8_t layer, uint16_t x,
                                                    uint16_t y, uint16_t width, uint16_t height)
{ return HAL_DISPLAY_CALL_(d, layer_invalidate, layer, x, y, width, height); }

#endif /* DRIVER_HAL_DISPLAY_H */
