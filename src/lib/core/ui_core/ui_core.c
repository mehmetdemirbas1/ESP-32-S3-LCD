#include "lib/ui_core.h"

#include <stdbool.h>
#include <stddef.h>

#include "port/attr.h"
#include "port/hal_time.h"

/*
 * Draw buffer: RGB565, partial rendering. 16 KB holds 10 full-width lines
 * of an 800 pixel wide window; larger areas are rendered in several strips.
 */
#define DRAW_BUF_BYTES (16u * 1024u)

/*
 * Colour lookup: RGB444 (the top 4 bits of each RGB565 channel) -> palette
 * index. 4096 entries, built once from the palette in ui_core_init().
 */
#define LUT_SIZE 4096u

static uint32_t s_draw_buf[DRAW_BUF_BYTES / sizeof(uint32_t)] ATTR_LARGE_RAM; /* 4-byte aligned for LVGL */
static uint8_t s_lut[LUT_SIZE] ATTR_LARGE_RAM;

static gfx_surface8_t s_target;
static lv_display_t  *s_display;
static uint32_t       s_flush_count;
static uint32_t       s_flush_pixels;

static uint8_t nearest_index(const uint32_t *palette, uint32_t r, uint32_t g, uint32_t b)
{
    uint32_t best = GFX_COLOR_WHITE;
    uint32_t best_dist = UINT32_MAX;

    /* Index 0 is the colour key and never a match. */
    for (uint32_t i = 1; i < GFX_L8_PALETTE_SIZE; i++) {
        int32_t  dr = (int32_t)((palette[i] >> 16) & 0xFFu) - (int32_t)r;
        int32_t  dg = (int32_t)((palette[i] >> 8) & 0xFFu) - (int32_t)g;
        int32_t  db = (int32_t)(palette[i] & 0xFFu) - (int32_t)b;
        uint32_t dist = (uint32_t)(dr * dr + dg * dg + db * db);

        if (dist < best_dist) {
            best_dist = dist;
            best = i;
        }
    }
    return (uint8_t)best;
}

static void lut_build(const uint32_t *palette)
{
    for (uint32_t i = 0; i < LUT_SIZE; i++) {
        /* 4-bit channel -> 8 bit: 0x0 -> 0x00, 0xF -> 0xFF */
        uint32_t r = ((i >> 8) & 0xFu) * 17u;
        uint32_t g = ((i >> 4) & 0xFu) * 17u;
        uint32_t b = (i & 0xFu) * 17u;

        if (r <= UI_CORE_KEY_LEVEL && g <= UI_CORE_KEY_LEVEL && b <= UI_CORE_KEY_LEVEL) {
            s_lut[i] = GFX_COLOR_TRANSPARENT;
        } else {
            s_lut[i] = nearest_index(palette, r, g, b);
        }
    }
}

/* RGB565 strip from LVGL -> palette indices in the framebuffer. */
static void flush_cb(lv_display_t *display, const lv_area_t *area, uint8_t *px_map)
{
    int32_t x1 = area->x1;
    int32_t y1 = area->y1;
    int32_t width = lv_area_get_width(area);
    int32_t height = lv_area_get_height(area);
    const uint16_t *src = (const uint16_t *)(const void *)px_map; /* buffer is 4-byte aligned */

    /* LVGL never flushes outside the display; checked anyway, this writes raw memory. */
    if (x1 >= 0 && y1 >= 0 && x1 + width <= (int32_t)s_target.width &&
        y1 + height <= (int32_t)s_target.height) {
        for (int32_t y = 0; y < height; y++) {
            uint8_t *dst = &s_target.pixels[(size_t)(y1 + y) * s_target.width + (size_t)x1];

            for (int32_t x = 0; x < width; x++) {
                uint32_t p = *src++;

                /* rrrrrggg gggbbbbb -> rrrr gggg bbbb */
                dst[x] = s_lut[((p >> 4) & 0xF00u) | ((p >> 3) & 0x0F0u) | ((p >> 1) & 0x00Fu)];
            }
        }
        s_flush_count++;
        s_flush_pixels += (uint32_t)(width * height);
        gfx_damage(&s_target, x1, y1, width, height);
    }
    lv_display_flush_ready(display);
}

status_t ui_core_init(const gfx_surface8_t *target, const uint32_t *palette)
{
    lv_obj_t *screen;

    if (target == NULL || target->pixels == NULL || palette == NULL ||
        target->width == 0u || target->height == 0u) {
        return STATUS_INVALID_ARG;
    }
    if (s_display != NULL) {
        return STATUS_BUSY; /* one display, started once */
    }
    /* A strip must hold at least one line. */
    if ((size_t)target->width * sizeof(uint16_t) > DRAW_BUF_BYTES) {
        return STATUS_NO_MEMORY;
    }

    s_target = *target;
    lut_build(palette);

    lv_init();
    lv_tick_set_cb(hal_time_ms);

    s_display = lv_display_create(target->width, target->height);
    if (s_display == NULL) {
        return STATUS_NO_MEMORY;
    }
    lv_display_set_color_format(s_display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(s_display, s_draw_buf, NULL, DRAW_BUF_BYTES,
                           LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(s_display, flush_cb);

    /* No theme is built: give the screen its base look here. */
    screen = lv_screen_active();
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(screen, lv_color_white(), 0);
    lv_obj_set_style_text_font(screen, UI_FONT_SMALL, 0);

    return STATUS_OK;
}

void ui_core_process(void)
{
    if (s_display != NULL) {
        (void)lv_timer_handler();
    }
}

void ui_core_get_stats(ui_core_stats_t *stats)
{
    lv_mem_monitor_t mon;

    if (stats == NULL) {
        return;
    }
    stats->pool_bytes          = 0;
    stats->pool_used_bytes     = 0;
    stats->pool_used_max_bytes = 0;
    stats->flush_count         = s_flush_count;
    stats->flush_pixels        = s_flush_pixels;
    if (s_display == NULL) {
        return;
    }
    lv_mem_monitor(&mon);
    stats->pool_bytes          = (uint32_t)mon.total_size;
    stats->pool_used_bytes     = (uint32_t)(mon.total_size - mon.free_size);
    stats->pool_used_max_bytes = (uint32_t)mon.max_used;
}
