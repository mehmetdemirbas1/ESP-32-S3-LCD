/*
 * Software layer compositor (hw/soft_display.h): composition rules (palette,
 * colour key, alpha, background) and the dirty-area bookkeeping that keeps
 * it cheap (only invalidated or recoloured areas are redrawn).
 *
 * A fake backend provides the frame buffer. Pixels the compositor must not
 * touch are pre-filled with SENTINEL.
 */
#include <string.h>

#include "hw/soft_display.h"
#include "unity.h"

#define W        32
#define H        16
#define SENTINEL 0xF00Du

#define RED      0xFF0000u
#define GREEN    0x00FF00u
#define BLUE     0x0000FFu
#define WHITE    0xFFFFFFu

/* --- Fake scan-out ---------------------------------------------------------------- */

static uint16_t s_fb[W * H];
static int      s_starts;
static int      s_vsyncs;

static status_t fake_start(void *ctx, const panel_desc_t *panel, uint16_t **framebuffer)
{
    (void)ctx;
    (void)panel;
    s_starts++;
    *framebuffer = s_fb;
    return STATUS_OK;
}

static status_t fake_stop(void *ctx)
{
    (void)ctx;
    return STATUS_OK;
}

static status_t fake_wait_vsync(void *ctx, uint32_t timeout_ms)
{
    (void)ctx;
    (void)timeout_ms;
    s_vsyncs++;
    return STATUS_OK;
}

static void fake_get_stats(void *ctx, display_stats_t *stats)
{
    (void)ctx;
    stats->frames = (uint32_t)s_vsyncs;
    stats->pixel_clock_hz = 1234u;
}

static const soft_display_backend_t s_backend = {
    .start      = fake_start,
    .stop       = fake_stop,
    .wait_vsync = fake_wait_vsync,
    .get_stats  = fake_get_stats,
};

static const panel_desc_t s_panel = {
    .name   = "test",
    .timing = { .h_active = W, .v_active = H },
};

/* --- Fixture ---------------------------------------------------------------------- */

static soft_display_t s_sd;
static hal_display_t  s_dev;
static uint8_t        s_bg[W * H];        /* L8, full screen */
static uint8_t        s_ui[16 * 8];       /* L8 window at (8, 4) */
static uint32_t       s_bg_pal[4] = { 0x000000u, RED, GREEN, BLUE };
static uint32_t       s_ui_pal[3] = { 0x000000u, WHITE, 0x00FFFFu };

#define UI_X 8
#define UI_Y 4
#define UI_W 16
#define UI_H 8

static uint16_t c565(uint32_t rgb)
{
    return soft_display_rgb565(rgb);
}

static uint16_t px(int x, int y)
{
    return s_fb[y * W + x];
}

static void frame(void)
{
    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_wait_vsync(&s_dev, 100));
}

static void fb_fill_sentinel(void)
{
    for (int i = 0; i < W * H; i++) {
        s_fb[i] = SENTINEL;
    }
}

static int fb_count(uint16_t value)
{
    int n = 0;

    for (int i = 0; i < W * H; i++) {
        n += (s_fb[i] == value) ? 1 : 0;
    }
    return n;
}

static uint32_t composed_pixels(void)
{
    display_stats_t stats;

    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_get_stats(&s_dev, &stats));
    return stats.composed_pixels;
}

static void bg_layer_start(void)
{
    display_layer_cfg_t cfg = {
        .format = DISPLAY_PIXFMT_L8, .buffer = s_bg, .width = W, .height = H, .alpha = 255,
    };

    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_layer_configure(&s_dev, 0, &cfg));
    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_layer_set_palette(&s_dev, 0, s_bg_pal, 4));
    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_layer_enable(&s_dev, 0, true));
}

static void ui_layer_start(void)
{
    display_layer_cfg_t cfg = {
        .format = DISPLAY_PIXFMT_L8, .buffer = s_ui, .x = UI_X, .y = UI_Y,
        .width = UI_W, .height = UI_H, .alpha = 255,
        .color_key_enable = true, .color_key_rgb = 0x000000u,
    };

    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_layer_configure(&s_dev, 1, &cfg));
    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_layer_set_palette(&s_dev, 1, s_ui_pal, 3));
    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_layer_enable(&s_dev, 1, true));
}

void setUp(void)
{
    s_starts = 0;
    s_vsyncs = 0;
    fb_fill_sentinel();
    /* Background: left half red (1), right half green (2), one blue (3) pixel. */
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            s_bg[y * W + x] = (x < W / 2) ? 1u : 2u;
        }
    }
    s_bg[2 * W + 30] = 3u;
    memset(s_ui, 0, sizeof(s_ui));

    soft_display_create(&s_sd, &s_backend, &s_dev);
    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_init(&s_dev, &s_panel));
}

void tearDown(void)
{
    (void)hal_display_deinit(&s_dev);
}

/* --- Tests ----------------------------------------------------------------------- */

static void test_init_starts_backend_and_composes_background(void)
{
    TEST_ASSERT_EQUAL_INT(1, s_starts);
    TEST_ASSERT_EQUAL_INT(STATUS_BUSY, hal_display_init(&s_dev, &s_panel));
    frame();
    TEST_ASSERT_EQUAL_INT(W * H, fb_count(0x0000u));
}

static void test_background_colour(void)
{
    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_set_background(&s_dev, BLUE));
    frame();
    TEST_ASSERT_EQUAL_INT(W * H, fb_count(c565(BLUE)));
}

static void test_nothing_is_composed_before_vsync(void)
{
    bg_layer_start();
    TEST_ASSERT_EQUAL_INT(W * H, fb_count(SENTINEL));
    frame();
    TEST_ASSERT_EQUAL_INT(0, fb_count(SENTINEL));
}

static void test_l8_layer_uses_its_palette(void)
{
    bg_layer_start();
    frame();
    TEST_ASSERT_EQUAL_HEX16(c565(RED), px(0, 0));
    TEST_ASSERT_EQUAL_HEX16(c565(GREEN), px(W - 1, H - 1));
    TEST_ASSERT_EQUAL_HEX16(c565(BLUE), px(30, 2));
}

static void test_colour_key_shows_the_layer_below(void)
{
    bg_layer_start();
    ui_layer_start();
    s_ui[0] = 1u;                       /* white at screen (8, 4) */
    s_ui[UI_W * UI_H - 1] = 2u;         /* cyan at screen (23, 11) */
    TEST_ASSERT_EQUAL_INT(STATUS_OK,
                          hal_display_layer_invalidate(&s_dev, 1, 0, 0, UI_W, UI_H));
    frame();
    TEST_ASSERT_EQUAL_HEX16(c565(WHITE), px(UI_X, UI_Y));
    TEST_ASSERT_EQUAL_HEX16(c565(0x00FFFFu), px(UI_X + UI_W - 1, UI_Y + UI_H - 1));
    TEST_ASSERT_EQUAL_HEX16(c565(RED), px(UI_X + 1, UI_Y));    /* index 0: transparent */
    TEST_ASSERT_EQUAL_HEX16(c565(GREEN), px(UI_X + 9, UI_Y + 1));
}

static void test_only_invalidated_area_is_redrawn(void)
{
    bg_layer_start();
    ui_layer_start();
    frame();
    fb_fill_sentinel();

    s_ui[3 * UI_W + 5] = 1u;            /* screen (13, 7) */
    s_ui[0] = 1u;                       /* changed but NOT invalidated */
    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_layer_invalidate(&s_dev, 1, 5, 3, 1, 1));
    frame();

    TEST_ASSERT_EQUAL_HEX16(c565(WHITE), px(UI_X + 5, UI_Y + 3));
    TEST_ASSERT_EQUAL_HEX16(SENTINEL, px(UI_X, UI_Y));
    TEST_ASSERT_EQUAL_INT(W * H - 1, fb_count(SENTINEL));
}

static void test_invalidate_is_clipped_to_the_layer(void)
{
    uint32_t before;

    bg_layer_start();
    ui_layer_start();
    frame();
    before = composed_pixels();
    TEST_ASSERT_EQUAL_INT(STATUS_OK,
                          hal_display_layer_invalidate(&s_dev, 1, UI_W - 2, UI_H - 1, 100, 100));
    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_layer_invalidate(&s_dev, 1, UI_W, 0, 4, 4));
    frame();
    TEST_ASSERT_EQUAL_UINT32(2u, composed_pixels() - before);
}

static void test_palette_animation_redraws_only_where_the_entry_is_used(void)
{
    uint32_t before;
    uint32_t yellow = 0xFFFF00u;

    bg_layer_start();
    frame();
    before = composed_pixels();
    fb_fill_sentinel();

    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_layer_update_palette(&s_dev, 0, 3, &yellow, 1));
    frame();
    TEST_ASSERT_EQUAL_UINT32(1u, composed_pixels() - before); /* the single blue pixel */
    TEST_ASSERT_EQUAL_HEX16(c565(yellow), px(30, 2));
    TEST_ASSERT_EQUAL_INT(W * H - 1, fb_count(SENTINEL));
}

static void test_unchanged_palette_entry_redraws_nothing(void)
{
    uint32_t before;

    bg_layer_start();
    frame();
    before = composed_pixels();
    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_layer_update_palette(&s_dev, 0, 1, &s_bg_pal[1], 1));
    frame();
    TEST_ASSERT_EQUAL_UINT32(0u, composed_pixels() - before);
}

static void test_palette_change_after_content_change_redraws_the_window(void)
{
    uint32_t before;
    uint32_t grey = 0x808080u;

    bg_layer_start();
    ui_layer_start();
    frame();
    /* The UI layer was drawn into: its index boxes are no longer known. */
    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_layer_invalidate(&s_dev, 1, 0, 0, 1, 1));
    frame();
    before = composed_pixels();
    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_layer_update_palette(&s_dev, 1, 1, &grey, 1));
    frame();
    TEST_ASSERT_EQUAL_UINT32((uint32_t)(UI_W * UI_H), composed_pixels() - before);
}

static void test_disabling_a_layer_uncovers_the_one_below(void)
{
    bg_layer_start();
    ui_layer_start();
    memset(s_ui, 1, sizeof(s_ui));
    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_layer_invalidate(&s_dev, 1, 0, 0, UI_W, UI_H));
    frame();
    TEST_ASSERT_EQUAL_HEX16(c565(WHITE), px(UI_X + 2, UI_Y + 2));

    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_layer_enable(&s_dev, 1, false));
    frame();
    TEST_ASSERT_EQUAL_HEX16(c565(RED), px(UI_X + 2, UI_Y + 2));
}

static void test_al44_half_alpha_blends(void)
{
    static uint8_t      al44[4] = { 0x81u, 0xF1u, 0x01u, 0x00u };
    uint32_t            pal[2] = { 0x000000u, WHITE };
    display_layer_cfg_t cfg = {
        .format = DISPLAY_PIXFMT_AL44, .buffer = al44, .width = 4, .height = 1, .alpha = 255,
    };
    uint16_t half;

    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_layer_configure(&s_dev, 1, &cfg));
    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_layer_set_palette(&s_dev, 1, pal, 2));
    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_layer_enable(&s_dev, 1, true));
    frame();

    half = px(0, 0); /* white at alpha 8/15 over black */
    TEST_ASSERT_TRUE(((half >> 11) & 0x1Fu) >= 15u && ((half >> 11) & 0x1Fu) <= 18u);
    TEST_ASSERT_EQUAL_HEX16(c565(WHITE), px(1, 0));
    TEST_ASSERT_EQUAL_HEX16(0x0000u, px(2, 0)); /* alpha 0 */
}

static void test_rgb565_layer_with_colour_key(void)
{
    static uint8_t      rgb565[2 * 2]; /* two pixels, little endian */
    display_layer_cfg_t cfg = {
        .format = DISPLAY_PIXFMT_RGB565, .buffer = rgb565, .x = 1, .y = 1, .width = 2,
        .height = 1, .alpha = 255, .color_key_enable = true, .color_key_rgb = 0x000000u,
    };
    uint16_t blue = c565(BLUE);

    rgb565[0] = (uint8_t)(blue & 0xFFu);
    rgb565[1] = (uint8_t)(blue >> 8);
    rgb565[2] = 0u; /* black = key */
    rgb565[3] = 0u;
    bg_layer_start();
    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_layer_configure(&s_dev, 1, &cfg));
    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_layer_enable(&s_dev, 1, true));
    frame();
    TEST_ASSERT_EQUAL_HEX16(blue, px(1, 1));
    TEST_ASSERT_EQUAL_HEX16(c565(RED), px(2, 1));
}

static void test_many_small_changes_are_all_drawn(void)
{
    bg_layer_start();
    ui_layer_start();
    frame();
    /* More separate areas than the dirty list holds: they get merged. */
    for (int i = 0; i < (int)UI_W; i += 2) {
        s_ui[(i % UI_H) * UI_W + i] = 1u;
        TEST_ASSERT_EQUAL_INT(STATUS_OK,
                              hal_display_layer_invalidate(&s_dev, 1, (uint16_t)i,
                                                           (uint16_t)(i % UI_H), 1, 1));
    }
    for (int i = 0; i < (int)SOFT_DISPLAY_DIRTY_MAX + 8; i++) {
        TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_set_sync_line(&s_dev, 0));
        TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_layer_invalidate(&s_dev, 1, (uint16_t)(i % UI_W),
                                                                      (uint16_t)(i % UI_H), 1, 1));
    }
    frame();
    for (int i = 0; i < (int)UI_W; i += 2) {
        TEST_ASSERT_EQUAL_HEX16(c565(WHITE), px(UI_X + i, UI_Y + (i % UI_H)));
    }
}

static void test_bad_arguments(void)
{
    display_layer_cfg_t too_big = {
        .format = DISPLAY_PIXFMT_L8, .buffer = s_bg, .x = 1, .width = W, .height = H, .alpha = 255,
    };
    display_layer_cfg_t no_buffer = {
        .format = DISPLAY_PIXFMT_L8, .width = 4, .height = 4, .alpha = 255,
    };
    display_stats_t stats;

    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARG, hal_display_layer_configure(&s_dev, 0, &too_big));
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARG, hal_display_layer_configure(&s_dev, 0, &no_buffer));
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARG, hal_display_layer_configure(&s_dev, 2, &no_buffer));
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARG,
                          hal_display_layer_update_palette(&s_dev, 0, 250, s_bg_pal, 7));
    TEST_ASSERT_EQUAL_INT(STATUS_INVALID_ARG, hal_display_set_sync_line(&s_dev, H + 1));
    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_get_stats(&s_dev, &stats));
    TEST_ASSERT_EQUAL_UINT32(1234u, stats.pixel_clock_hz);

    TEST_ASSERT_EQUAL_INT(STATUS_OK, hal_display_deinit(&s_dev));
    TEST_ASSERT_EQUAL_INT(STATUS_NOT_READY, hal_display_wait_vsync(&s_dev, 10));
    TEST_ASSERT_EQUAL_INT(STATUS_NOT_READY, hal_display_set_background(&s_dev, RED));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_init_starts_backend_and_composes_background);
    RUN_TEST(test_background_colour);
    RUN_TEST(test_nothing_is_composed_before_vsync);
    RUN_TEST(test_l8_layer_uses_its_palette);
    RUN_TEST(test_colour_key_shows_the_layer_below);
    RUN_TEST(test_only_invalidated_area_is_redrawn);
    RUN_TEST(test_invalidate_is_clipped_to_the_layer);
    RUN_TEST(test_palette_animation_redraws_only_where_the_entry_is_used);
    RUN_TEST(test_unchanged_palette_entry_redraws_nothing);
    RUN_TEST(test_palette_change_after_content_change_redraws_the_window);
    RUN_TEST(test_disabling_a_layer_uncovers_the_one_below);
    RUN_TEST(test_al44_half_alpha_blends);
    RUN_TEST(test_rgb565_layer_with_colour_key);
    RUN_TEST(test_many_small_changes_are_all_drawn);
    RUN_TEST(test_bad_arguments);
    return UNITY_END();
}
