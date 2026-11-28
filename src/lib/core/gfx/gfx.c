#include "lib/gfx.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#define CUBE_STEPS  6u
#define GREY_STEPS  24u

/* Substitute for 0x000000, which is reserved for the transparent index. */
#define RGB_NEAR_BLACK 0x010101u

static const uint32_t s_named[GFX_COLOR_CUBE_BASE] = {
    [GFX_COLOR_TRANSPARENT] = GFX_L8_COLOR_KEY_RGB,
    [GFX_COLOR_WHITE]       = 0xFFFFFFu,
    [GFX_COLOR_RED]         = 0xFF2020u,
    [GFX_COLOR_AMBER]       = 0xFFB000u,
    [GFX_COLOR_GREEN]       = 0x20D040u,
    [GFX_COLOR_BLUE]        = 0x2060FFu,
    [GFX_COLOR_CYAN]        = 0x00E0FFu,
    [GFX_COLOR_BLACK]       = RGB_NEAR_BLACK,
};

/* 0, 51, 102, 153, 204, 255 */
static uint32_t cube_level(uint32_t step)
{
    return (step * 255u) / (CUBE_STEPS - 1u);
}

void gfx_l8_palette(uint32_t *palette)
{
    uint32_t i;

    for (i = 0; i < GFX_COLOR_CUBE_BASE; i++) {
        palette[i] = s_named[i];
    }
    for (i = 0; i < CUBE_STEPS * CUBE_STEPS * CUBE_STEPS; i++) {
        uint32_t r = cube_level(i / (CUBE_STEPS * CUBE_STEPS));
        uint32_t g = cube_level((i / CUBE_STEPS) % CUBE_STEPS);
        uint32_t b = cube_level(i % CUBE_STEPS);

        palette[GFX_COLOR_CUBE_BASE + i] = (r << 16) | (g << 8) | b;
    }
    for (i = 0; i < GREY_STEPS; i++) {
        uint32_t level = 8u + i * 10u; /* 8 .. 238 */

        palette[GFX_COLOR_GREY_BASE + i] = (level << 16) | (level << 8) | level;
    }

    /* Only index 0 may be pure black (see the header). */
    for (i = 1; i < GFX_L8_PALETTE_SIZE; i++) {
        if (palette[i] == GFX_L8_COLOR_KEY_RGB) {
            palette[i] = RGB_NEAR_BLACK;
        }
    }
}

uint8_t gfx_l8_from_rgb(uint8_t r, uint8_t g, uint8_t b)
{
    /* Round each channel to the nearest of the 6 cube levels (51 apart). */
    uint32_t ri = ((uint32_t)r + 25u) / 51u;
    uint32_t gi = ((uint32_t)g + 25u) / 51u;
    uint32_t bi = ((uint32_t)b + 25u) / 51u;

    return (uint8_t)(GFX_COLOR_CUBE_BASE + ri * CUBE_STEPS * CUBE_STEPS + gi * CUBE_STEPS + bi);
}

/* Clips (x, y, width, height) to the surface; false when nothing is left. */
static bool clip(const gfx_surface8_t *surface, int32_t *x, int32_t *y, int32_t *width,
                 int32_t *height)
{
    int32_t x0 = (*x < 0) ? 0 : *x;
    int32_t y0 = (*y < 0) ? 0 : *y;
    int64_t x1 = (int64_t)*x + *width;   /* 64 bit: no overflow for any input */
    int64_t y1 = (int64_t)*y + *height;

    if (x1 > (int64_t)surface->width) {
        x1 = surface->width;
    }
    if (y1 > (int64_t)surface->height) {
        y1 = surface->height;
    }
    if ((int64_t)x0 >= x1 || (int64_t)y0 >= y1) {
        return false;
    }
    *x = x0;
    *y = y0;
    *width = (int32_t)(x1 - x0);
    *height = (int32_t)(y1 - y0);
    return true;
}

void gfx_damage(const gfx_surface8_t *surface, int32_t x, int32_t y, int32_t width,
                int32_t height)
{
    if (surface->damage != NULL && clip(surface, &x, &y, &width, &height)) {
        surface->damage(surface->damage_ctx, x, y, width, height);
    }
}

void gfx_clear(const gfx_surface8_t *surface, uint8_t value)
{
    memset(surface->pixels, value, (size_t)surface->width * surface->height);
    gfx_damage(surface, 0, 0, surface->width, surface->height);
}

void gfx_fill_rect(const gfx_surface8_t *surface, int32_t x, int32_t y, int32_t width,
                   int32_t height, uint8_t value)
{
    if (!clip(surface, &x, &y, &width, &height)) {
        return;
    }
    for (int32_t row = y; row < y + height; row++) {
        memset(&surface->pixels[(size_t)row * surface->width + (size_t)x], value, (size_t)width);
    }
    if (surface->damage != NULL) {
        surface->damage(surface->damage_ctx, x, y, width, height);
    }
}

void gfx_draw_rect(const gfx_surface8_t *surface, int32_t x, int32_t y, int32_t width,
                   int32_t height, int32_t thickness, uint8_t value)
{
    if (thickness <= 0 || width <= 0 || height <= 0) {
        return;
    }
    if (2 * thickness >= width || 2 * thickness >= height) {
        gfx_fill_rect(surface, x, y, width, height, value);
        return;
    }
    gfx_fill_rect(surface, x, y, width, thickness, value);
    gfx_fill_rect(surface, x, y + height - thickness, width, thickness, value);
    gfx_fill_rect(surface, x, y + thickness, thickness, height - 2 * thickness, value);
    gfx_fill_rect(surface, x + width - thickness, y + thickness, thickness,
                  height - 2 * thickness, value);
}
