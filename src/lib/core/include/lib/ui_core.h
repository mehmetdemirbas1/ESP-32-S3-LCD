/*
 * LVGL on the 8-bit UI display layer.
 *
 * LVGL renders RGB565 into a small buffer (partial mode: only the areas
 * that changed). The flush step converts each pixel to an index of the UI
 * palette and writes it into the layer's framebuffer:
 *
 *   - dark pixels (every channel at or below UI_CORE_KEY_LEVEL) become
 *     index 0, the transparent colour key: the background layer shows there;
 *   - everything else becomes the nearest palette colour.
 *
 * So for LVGL, BLACK MEANS TRANSPARENT. The screen background is black;
 * anti-aliased edges fade towards black and, on the panel, into the
 * (dark) background image. Opaque black cannot be drawn through LVGL.
 *
 * Threading: LVGL is not thread-safe. Every lv_* call, ui_core_init() and
 * ui_core_process() must come from the same task.
 */
#ifndef LIB_UI_CORE_H
#define LIB_UI_CORE_H

#include <stdint.h>

#include "port/status.h"
#include "lib/gfx.h"
#include "lvgl.h"

/* 8-bit channel value at or below which a pixel counts as transparent (about 13 %). */
#define UI_CORE_KEY_LEVEL 0x22u

/* Fonts: project fonts when generated (tools/make_fonts.py), else LVGL's built-in ones. */
#if UI_CORE_CUSTOM_FONTS
#define UI_FONT_SMALL  (&ui_font_small)   /* 14 px */
#define UI_FONT_TEXT   (&ui_font_text)    /* 22 px */
#define UI_FONT_DIGITS (&ui_font_digits)  /* 48 px, digits, - . : and N R only */
#define UI_FONT_VALUE  (&ui_font_value)   /* 26 px, digits, space % , - . : C degree */
#define UI_FONT_BIG    (&ui_font_big)     /* 96 px, digits and - . only */
#else
#define UI_FONT_SMALL  (&lv_font_montserrat_14)
#define UI_FONT_TEXT   (&lv_font_montserrat_22)
#define UI_FONT_DIGITS (&lv_font_montserrat_48)
#define UI_FONT_VALUE  (&lv_font_montserrat_26)
#define UI_FONT_BIG    (&lv_font_montserrat_48)
#endif

typedef struct {
    uint32_t pool_bytes;          /* LVGL memory pool */
    uint32_t pool_used_bytes;
    uint32_t pool_used_max_bytes;
    uint32_t flush_count;         /* areas written to the framebuffer since start */
    uint32_t flush_pixels;        /* pixels written since start (wraps) */
} ui_core_stats_t;

/*
 * Starts LVGL on `target` (the framebuffer of the UI layer, one byte per
 * pixel) with `palette` (GFX_L8_PALETTE_SIZE entries, index 0 = colour
 * key; the same palette must be loaded into the display layer).
 * Every area written is reported through the target's damage callback
 * (gfx_surface8_t.damage), so a software compositor redraws only that.
 * Sets up the active screen: black (transparent) background, white text.
 */
status_t ui_core_init(const gfx_surface8_t *target, const uint32_t *palette);

/* Runs LVGL: animations, timers, redraw of changed areas. Call once per display frame. */
void ui_core_process(void);

/* All zero before ui_core_init(). */
void ui_core_get_stats(ui_core_stats_t *stats);

#endif /* LIB_UI_CORE_H */
