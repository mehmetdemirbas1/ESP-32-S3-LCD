#include <string.h>

#include "lib/gfx.h"
#include "unity.h"

#define W     16
#define H     8
#define GUARD 16
#define EMPTY 0xEEu
#define INK   0x55u

/* Surface with guard bytes before and after, to catch out-of-bounds writes. */
static uint8_t        s_memory[GUARD + W * H + GUARD];
static gfx_surface8_t s_surface;

void setUp(void)
{
    memset(s_memory, EMPTY, sizeof(s_memory));
    s_surface.pixels = &s_memory[GUARD];
    s_surface.width  = W;
    s_surface.height = H;
    s_surface.damage = NULL;
    s_surface.damage_ctx = NULL;
}

void tearDown(void)
{
    TEST_ASSERT_EACH_EQUAL_UINT8(EMPTY, s_memory, GUARD);
    TEST_ASSERT_EACH_EQUAL_UINT8(EMPTY, &s_memory[GUARD + W * H], GUARD);
}

static uint8_t at(int x, int y)
{
    return s_surface.pixels[y * W + x];
}

static int count(uint8_t value)
{
    int n = 0;

    for (int i = 0; i < W * H; i++) {
        n += (s_surface.pixels[i] == value) ? 1 : 0;
    }
    return n;
}

/* --- Rectangles ------------------------------------------------------------ */

static void test_clear_fills_everything(void)
{
    gfx_clear(&s_surface, INK);
    TEST_ASSERT_EQUAL_INT(W * H, count(INK));
}

static void test_fill_rect_inside(void)
{
    gfx_fill_rect(&s_surface, 2, 1, 5, 3, INK);

    TEST_ASSERT_EQUAL_INT(15, count(INK));
    TEST_ASSERT_EQUAL_HEX8(INK, at(2, 1));
    TEST_ASSERT_EQUAL_HEX8(INK, at(6, 3));
    TEST_ASSERT_EQUAL_HEX8(EMPTY, at(1, 1));
    TEST_ASSERT_EQUAL_HEX8(EMPTY, at(7, 3));
    TEST_ASSERT_EQUAL_HEX8(EMPTY, at(2, 0));
    TEST_ASSERT_EQUAL_HEX8(EMPTY, at(2, 4));
}

static void test_fill_rect_is_clipped_at_every_edge(void)
{
    gfx_fill_rect(&s_surface, -3, -2, 5, 4, INK);          /* top left: 2 x 2 remain */
    TEST_ASSERT_EQUAL_INT(4, count(INK));
    TEST_ASSERT_EQUAL_HEX8(INK, at(1, 1));

    gfx_fill_rect(&s_surface, W - 2, H - 1, 10, 10, INK);  /* bottom right: 2 x 1 remain */
    TEST_ASSERT_EQUAL_INT(6, count(INK));
    TEST_ASSERT_EQUAL_HEX8(INK, at(W - 1, H - 1));
}

static void test_fill_rect_outside_or_empty_draws_nothing(void)
{
    gfx_fill_rect(&s_surface, W, 0, 4, 4, INK);
    gfx_fill_rect(&s_surface, 0, H, 4, 4, INK);
    gfx_fill_rect(&s_surface, -10, 0, 10, 4, INK);
    gfx_fill_rect(&s_surface, 0, -10, 4, 10, INK);
    gfx_fill_rect(&s_surface, 3, 3, 0, 4, INK);
    gfx_fill_rect(&s_surface, 3, 3, 4, -1, INK);
    TEST_ASSERT_EQUAL_INT(0, count(INK));
}

static void test_fill_rect_larger_than_surface(void)
{
    gfx_fill_rect(&s_surface, -100, -100, 1000, 1000, INK);
    TEST_ASSERT_EQUAL_INT(W * H, count(INK));
}

static void test_draw_rect_is_an_outline(void)
{
    gfx_draw_rect(&s_surface, 1, 1, 8, 6, 1, INK);

    TEST_ASSERT_EQUAL_INT(2 * 8 + 2 * (6 - 2), count(INK));
    TEST_ASSERT_EQUAL_HEX8(INK, at(1, 1));
    TEST_ASSERT_EQUAL_HEX8(INK, at(8, 6));
    TEST_ASSERT_EQUAL_HEX8(EMPTY, at(2, 2));   /* inside stays untouched */
    TEST_ASSERT_EQUAL_HEX8(EMPTY, at(0, 0));
}

static void test_draw_rect_too_thick_becomes_filled(void)
{
    gfx_draw_rect(&s_surface, 0, 0, 6, 4, 2, INK);
    TEST_ASSERT_EQUAL_INT(24, count(INK));
}

/* --- Palette --------------------------------------------------------------- */

static void test_palette_only_index_0_is_the_colour_key(void)
{
    uint32_t palette[GFX_L8_PALETTE_SIZE];

    gfx_l8_palette(palette);
    TEST_ASSERT_EQUAL_HEX32(GFX_L8_COLOR_KEY_RGB, palette[GFX_COLOR_TRANSPARENT]);
    for (uint32_t i = 1; i < GFX_L8_PALETTE_SIZE; i++) {
        /* The colour key must work whether it is compared before or after the lookup. */
        TEST_ASSERT_TRUE_MESSAGE(palette[i] != GFX_L8_COLOR_KEY_RGB, "second entry equals the key");
        TEST_ASSERT_EQUAL_HEX32(0, palette[i] & 0xFF000000u);
    }
}

static void test_palette_named_colours(void)
{
    uint32_t palette[GFX_L8_PALETTE_SIZE];

    gfx_l8_palette(palette);
    TEST_ASSERT_EQUAL_HEX32(0xFFFFFF, palette[GFX_COLOR_WHITE]);
    TEST_ASSERT_TRUE(((palette[GFX_COLOR_RED] >> 16) & 0xFFu) > 0xC0u);
    TEST_ASSERT_TRUE(((palette[GFX_COLOR_GREEN] >> 8) & 0xFFu) > 0xC0u);
    TEST_ASSERT_TRUE((palette[GFX_COLOR_BLUE] & 0xFFu) > 0xC0u);
}

static void test_palette_cube_matches_from_rgb(void)
{
    uint32_t palette[GFX_L8_PALETTE_SIZE];

    gfx_l8_palette(palette);
    TEST_ASSERT_EQUAL_HEX32(0xFFFFFF, palette[gfx_l8_from_rgb(255, 255, 255)]);
    TEST_ASSERT_EQUAL_HEX32(0xFF0000, palette[gfx_l8_from_rgb(255, 0, 0)]);
    TEST_ASSERT_EQUAL_HEX32(0x00FF00, palette[gfx_l8_from_rgb(0, 255, 0)]);
    TEST_ASSERT_EQUAL_HEX32(0x0000FF, palette[gfx_l8_from_rgb(0, 0, 255)]);
    TEST_ASSERT_EQUAL_HEX32(0x336699, palette[gfx_l8_from_rgb(0x33, 0x66, 0x99)]);
    /* Rounds to the nearest cube level (51 apart). */
    TEST_ASSERT_EQUAL_HEX32(0x336699, palette[gfx_l8_from_rgb(0x40, 0x5A, 0xA0)]);
}

static void test_from_rgb_stays_inside_the_cube(void)
{
    for (int v = 0; v < 256; v += 5) {
        uint8_t index = gfx_l8_from_rgb((uint8_t)v, (uint8_t)(255 - v), (uint8_t)v);

        TEST_ASSERT_TRUE(index >= GFX_COLOR_CUBE_BASE && index < GFX_COLOR_GREY_BASE);
    }
}

static void test_grey_ramp_gets_lighter(void)
{
    uint32_t palette[GFX_L8_PALETTE_SIZE];

    gfx_l8_palette(palette);
    for (uint32_t i = GFX_COLOR_GREY_BASE; i < GFX_L8_PALETTE_SIZE; i++) {
        uint32_t r = (palette[i] >> 16) & 0xFFu;

        TEST_ASSERT_EQUAL_HEX32(r * 0x010101u, palette[i]); /* r == g == b */
        if (i > GFX_COLOR_GREY_BASE) {
            TEST_ASSERT_TRUE(palette[i] > palette[i - 1u]);
        }
    }
}

static void test_al44_pixel(void)
{
    TEST_ASSERT_EQUAL_HEX8(0x00, GFX_AL44(0, 0));
    TEST_ASSERT_EQUAL_HEX8(0xF1, GFX_AL44(15, GFX_COLOR_WHITE));
    TEST_ASSERT_EQUAL_HEX8(0x83, GFX_AL44(8, GFX_COLOR_AMBER));
}

/* --- Damage reports ---------------------------------------------------------- */

typedef struct {
    int     calls;
    int32_t x, y, w, h; /* last report */
} damage_log_t;

static void record_damage(void *ctx, int32_t x, int32_t y, int32_t width, int32_t height)
{
    damage_log_t *log = ctx;

    log->calls++;
    log->x = x;
    log->y = y;
    log->w = width;
    log->h = height;
}

static void test_damage_reports_the_clipped_rectangle(void)
{
    damage_log_t log = {0};

    s_surface.damage = record_damage;
    s_surface.damage_ctx = &log;
    gfx_fill_rect(&s_surface, -3, 5, 6, 10, INK);

    TEST_ASSERT_EQUAL_INT(1, log.calls);
    TEST_ASSERT_EQUAL_INT(0, log.x);
    TEST_ASSERT_EQUAL_INT(5, log.y);
    TEST_ASSERT_EQUAL_INT(3, log.w);
    TEST_ASSERT_EQUAL_INT(H - 5, log.h);
}

static void test_damage_not_reported_for_nothing_drawn(void)
{
    damage_log_t log = {0};

    s_surface.damage = record_damage;
    s_surface.damage_ctx = &log;
    gfx_fill_rect(&s_surface, W, 0, 4, 4, INK);
    gfx_fill_rect(&s_surface, 0, 0, 0, 4, INK);
    gfx_damage(&s_surface, -10, -10, 5, 5);

    TEST_ASSERT_EQUAL_INT(0, log.calls);
}

static void test_damage_clear_and_outline(void)
{
    damage_log_t log = {0};

    s_surface.damage = record_damage;
    s_surface.damage_ctx = &log;
    gfx_clear(&s_surface, INK);
    TEST_ASSERT_EQUAL_INT(1, log.calls);
    TEST_ASSERT_EQUAL_INT(W, log.w);
    TEST_ASSERT_EQUAL_INT(H, log.h);

    gfx_draw_rect(&s_surface, 0, 0, W, H, 1, EMPTY);
    TEST_ASSERT_EQUAL_INT(1 + 4, log.calls); /* one report per side */
}

static void test_damage_huge_rectangle_does_not_overflow(void)
{
    damage_log_t log = {0};

    s_surface.damage = record_damage;
    s_surface.damage_ctx = &log;
    gfx_damage(&s_surface, INT32_MAX - 1, 0, INT32_MAX, 1);
    TEST_ASSERT_EQUAL_INT(0, log.calls);
    gfx_damage(&s_surface, INT32_MIN, INT32_MIN, INT32_MAX, INT32_MAX);
    TEST_ASSERT_EQUAL_INT(0, log.calls); /* ends at -2: still outside */
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_clear_fills_everything);
    RUN_TEST(test_fill_rect_inside);
    RUN_TEST(test_fill_rect_is_clipped_at_every_edge);
    RUN_TEST(test_fill_rect_outside_or_empty_draws_nothing);
    RUN_TEST(test_fill_rect_larger_than_surface);
    RUN_TEST(test_draw_rect_is_an_outline);
    RUN_TEST(test_draw_rect_too_thick_becomes_filled);
    RUN_TEST(test_palette_only_index_0_is_the_colour_key);
    RUN_TEST(test_palette_named_colours);
    RUN_TEST(test_palette_cube_matches_from_rgb);
    RUN_TEST(test_from_rgb_stays_inside_the_cube);
    RUN_TEST(test_grey_ramp_gets_lighter);
    RUN_TEST(test_al44_pixel);
    RUN_TEST(test_damage_reports_the_clipped_rectangle);
    RUN_TEST(test_damage_not_reported_for_nothing_drawn);
    RUN_TEST(test_damage_clear_and_outline);
    RUN_TEST(test_damage_huge_rectangle_does_not_overflow);
    return UNITY_END();
}
