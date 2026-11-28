/*
 * ui_core end to end: real LVGL rendering into a small 8-bit surface.
 * Checks the rules the rest of the UI depends on: black is transparent,
 * colours land on the expected palette entries, and partial redraws
 * (ui_needle) leave nothing behind.
 *
 * LVGL can be started only once per process, so the tests share one
 * display and run in the order given in main().
 */
#include <string.h>

#include "lib/gfx.h"
#include "lib/ui_core.h"
#include "lib/ui_needle.h"
#include "support/stubs.h"
#include "unity.h"

#define W        96
#define H        64
#define GUARD    32
#define UNTOUCHED 0xAAu

static uint8_t        s_memory[GUARD + W * H + GUARD];
static gfx_surface8_t s_surface;
static uint32_t       s_palette[GFX_L8_PALETTE_SIZE];

/* Everything the flush step reports through the surface's damage callback. */
static uint32_t       s_damage_pixels;
static uint32_t       s_damage_outside;

static void on_damage(void *ctx, int32_t x, int32_t y, int32_t width, int32_t height)
{
    (void)ctx;
    s_damage_pixels += (uint32_t)(width * height);
    if (x < 0 || y < 0 || x + width > W || y + height > H) {
        s_damage_outside++;
    }
}

void setUp(void) {}

void tearDown(void)
{
    /* The flush step writes raw memory: it must stay inside the surface. */
    TEST_ASSERT_EACH_EQUAL_UINT8(UNTOUCHED, s_memory, GUARD);
    TEST_ASSERT_EACH_EQUAL_UINT8(UNTOUCHED, &s_memory[GUARD + W * H], GUARD);
}

/* One display frame: time moves on, LVGL redraws what changed. */
static void frame(void)
{
    test_clock_advance_ms(20);
    ui_core_process();
}

static uint8_t at(int x, int y)
{
    return s_surface.pixels[y * W + x];
}

static int count_not(uint8_t value)
{
    int n = 0;

    for (int i = 0; i < W * H; i++) {
        n += (s_surface.pixels[i] != value) ? 1 : 0;
    }
    return n;
}

static lv_obj_t *box(int x, int y, int w, int h, uint32_t rgb)
{
    lv_obj_t *obj = lv_obj_create(lv_screen_active());

    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_bg_color(obj, lv_color_hex(rgb), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    return obj;
}

/* --- Tests (in order) ------------------------------------------------------ */

static void test_init_rejects_bad_arguments(void)
{
    gfx_surface8_t no_pixels = { .pixels = NULL, .width = W, .height = H };

    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARG, ui_core_init(NULL, s_palette));
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARG, ui_core_init(&s_surface, NULL));
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARG, ui_core_init(&no_pixels, s_palette));
}

static void test_stats_are_zero_before_init(void)
{
    ui_core_stats_t stats;

    memset(&stats, 0xFF, sizeof(stats));
    ui_core_get_stats(&stats);
    TEST_ASSERT_EQUAL_UINT32(0, stats.pool_bytes);
    TEST_ASSERT_EQUAL_UINT32(0, stats.flush_count);
}

static void test_init_once(void)
{
    TEST_ASSERT_EQUAL_INT(STATUS_OK, ui_core_init(&s_surface, s_palette));
    TEST_ASSERT_EQUAL_INT(STATUS_BUSY, ui_core_init(&s_surface, s_palette));
}

static void test_empty_screen_is_fully_transparent(void)
{
    ui_core_stats_t stats;

    frame();
    TEST_ASSERT_EQUAL_INT(0, count_not(GFX_COLOR_TRANSPARENT));

    ui_core_get_stats(&stats);
    TEST_ASSERT_TRUE(stats.pool_bytes > 0u);
    TEST_ASSERT_TRUE(stats.pool_used_bytes > 0u);
    TEST_ASSERT_TRUE(stats.flush_pixels >= (uint32_t)(W * H));
}

static void test_colours_map_to_palette_entries(void)
{
    lv_obj_t *white = box(0, 0, 10, 10, 0xFFFFFF);
    lv_obj_t *red   = box(20, 0, 10, 10, 0xFF0000);
    lv_obj_t *grey  = box(40, 0, 10, 10, 0x808080);

    frame();
    TEST_ASSERT_EQUAL_HEX32(0xFFFFFF, s_palette[at(5, 5)]);
    TEST_ASSERT_EQUAL_UINT8(gfx_l8_from_rgb(255, 0, 0), at(25, 5));
    /* Greys use the grey ramp, not the coarser colour cube. */
    TEST_ASSERT_TRUE(at(45, 5) >= GFX_COLOR_GREY_BASE);
    /* Between the boxes nothing was drawn. */
    TEST_ASSERT_EQUAL_UINT8(GFX_COLOR_TRANSPARENT, at(15, 5));
    TEST_ASSERT_EQUAL_UINT8(GFX_COLOR_TRANSPARENT, at(5, 15));

    lv_obj_delete(white);
    lv_obj_delete(red);
    lv_obj_delete(grey);
    frame();
    TEST_ASSERT_EQUAL_INT(0, count_not(GFX_COLOR_TRANSPARENT));
}

static void test_dark_colours_are_transparent(void)
{
    /* At or below UI_CORE_KEY_LEVEL in every channel: the colour key. */
    lv_obj_t *black = box(0, 0, 10, 10, 0x000000);
    lv_obj_t *dark  = box(20, 0, 10, 10, 0x202020);
    /* Clearly above it: drawn. */
    lv_obj_t *dim   = box(40, 0, 10, 10, 0x404040);

    frame();
    TEST_ASSERT_EQUAL_UINT8(GFX_COLOR_TRANSPARENT, at(5, 5));
    TEST_ASSERT_EQUAL_UINT8(GFX_COLOR_TRANSPARENT, at(25, 5));
    TEST_ASSERT_TRUE(at(45, 5) != GFX_COLOR_TRANSPARENT);

    lv_obj_delete(black);
    lv_obj_delete(dark);
    lv_obj_delete(dim);
    frame();
}

static void test_nothing_is_ever_drawn_with_index_0_colour_as_opaque(void)
{
    /* Every non-transparent pixel must show a non-black palette colour. */
    lv_obj_t *obj = box(4, 4, 40, 40, 0x30C0F0);

    frame();
    for (int i = 0; i < W * H; i++) {
        uint8_t index = s_surface.pixels[i];

        if (index != GFX_COLOR_TRANSPARENT) {
            TEST_ASSERT_TRUE(s_palette[index] != GFX_L8_COLOR_KEY_RGB);
        }
    }
    lv_obj_delete(obj);
    frame();
}

static void test_needle_moves_without_leaving_pixels_behind(void)
{
    static uint8_t reference[W * H];
    lv_obj_t      *needle = ui_needle_create(lv_screen_active(), 28, 4, 3, lv_color_white());

    TEST_ASSERT_NOT_NULL(needle);
    ui_needle_set_pivot(needle, W / 2, H / 2);
    frame();

    /* Straight up: the line is on the pivot's column, above the pivot. */
    TEST_ASSERT_TRUE(at(W / 2, H / 2 - 20) != GFX_COLOR_TRANSPARENT);
    TEST_ASSERT_EQUAL_UINT8(GFX_COLOR_TRANSPARENT, at(W / 2 + 20, H / 2));
    TEST_ASSERT_EQUAL_UINT8(GFX_COLOR_TRANSPARENT, at(W / 2, H / 2 + 20));

    /* A quarter turn clockwise: now to the right of the pivot. */
    ui_needle_set_angle(needle, 900);
    frame();
    TEST_ASSERT_TRUE(at(W / 2 + 20, H / 2) != GFX_COLOR_TRANSPARENT);
    TEST_ASSERT_EQUAL_UINT8(GFX_COLOR_TRANSPARENT, at(W / 2, H / 2 - 20));

    /* Sweep in small steps, then compare with a full redraw of the same state. */
    for (int angle = 900; angle <= 3600 + 450; angle += 37) {
        ui_needle_set_angle(needle, angle);
        frame();
    }
    memcpy(reference, s_surface.pixels, sizeof(reference));
    lv_obj_invalidate(lv_screen_active());
    frame();
    TEST_ASSERT_EQUAL_HEX8_ARRAY(reference, s_surface.pixels, W * H);

    lv_obj_delete(needle);
    frame();
    TEST_ASSERT_EQUAL_INT(0, count_not(GFX_COLOR_TRANSPARENT));
}

static void test_every_flush_is_reported_as_damage(void)
{
    ui_core_stats_t stats;

    ui_core_get_stats(&stats);
    TEST_ASSERT_EQUAL_UINT32(stats.flush_pixels, s_damage_pixels);
    TEST_ASSERT_EQUAL_UINT32(0, s_damage_outside);
}

static void test_unchanged_screen_is_not_redrawn(void)
{
    ui_core_stats_t before;
    ui_core_stats_t after;

    frame();
    ui_core_get_stats(&before);
    for (int i = 0; i < 10; i++) {
        frame();
    }
    ui_core_get_stats(&after);
    TEST_ASSERT_EQUAL_UINT32(before.flush_pixels, after.flush_pixels);
}

int main(void)
{
    memset(s_memory, UNTOUCHED, sizeof(s_memory));
    s_surface.pixels = &s_memory[GUARD];
    s_surface.width  = W;
    s_surface.height = H;
    s_surface.damage = on_damage;
    gfx_l8_palette(s_palette);

    UNITY_BEGIN();
    RUN_TEST(test_init_rejects_bad_arguments);
    RUN_TEST(test_stats_are_zero_before_init);
    RUN_TEST(test_init_once);
    RUN_TEST(test_empty_screen_is_fully_transparent);
    RUN_TEST(test_colours_map_to_palette_entries);
    RUN_TEST(test_dark_colours_are_transparent);
    RUN_TEST(test_nothing_is_ever_drawn_with_index_0_colour_as_opaque);
    RUN_TEST(test_needle_moves_without_leaving_pixels_behind);
    RUN_TEST(test_every_flush_is_reported_as_damage);
    RUN_TEST(test_unchanged_screen_is_not_redrawn);
    return UNITY_END();
}
