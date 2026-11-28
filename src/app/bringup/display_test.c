#include "bringup/display_test.h"

#include <stddef.h>
#include <string.h>

#include "port/hal_time.h"
#include "lib/log.h"

#define TAG "disptest"

#define STRIP_HEIGHT       48u
#define BAR_COUNT          32u
#define TEST_LAYER         0u
#define BACKGROUND_STEP_MS 2000u

static const struct {
    const char *name;
    uint32_t    rgb;
} s_backgrounds[] = {
    { "red",   0xFF0000u }, { "green", 0x00FF00u }, { "blue", 0x0000FFu },
    { "white", 0xFFFFFFu }, { "black", 0x000000u }, { "grey", 0x808080u },
};
#define BACKGROUND_COUNT (sizeof(s_backgrounds) / sizeof(s_backgrounds[0]))

static const board_t *s_board;
static uint32_t       s_background_index;
static uint32_t       s_last_background_ms;

static void palette_build(uint32_t *palette)
{
    static const uint32_t solid[8] = {
        0x000000u, 0xFF0000u, 0x00FF00u, 0x0000FFu,
        0xFFFF00u, 0x00FFFFu, 0xFF00FFu, 0xFFFFFFu,
    };

    for (uint32_t bit = 0; bit < 8u; bit++) {
        palette[bit]       = (1u << bit) << 16; /* red   */
        palette[8u + bit]  = (1u << bit) << 8;  /* green */
        palette[16u + bit] = (1u << bit);       /* blue  */
        palette[24u + bit] = solid[bit];
    }
}

static void strip_fill(uint8_t *strip, uint16_t width)
{
    uint16_t bar_width = (uint16_t)(width / BAR_COUNT);

    for (uint16_t x = 0; x < width; x++) {
        uint32_t bar = x / bar_width;

        strip[x] = (uint8_t)((bar < BAR_COUNT) ? bar : (BAR_COUNT - 1u));
    }
    for (uint16_t y = 1; y < STRIP_HEIGHT; y++) {
        memcpy(&strip[(size_t)y * width], strip, width);
    }
}

static status_t display_test_start(const board_t *board)
{
    uint32_t            palette[BAR_COUNT];
    display_layer_cfg_t cfg = {0};
    const panel_desc_t *panel;
    status_t            st;

    if (board == NULL || board->panel == NULL) {
        return STATUS_INVALID_ARG;
    }
    panel = board->panel;
    if (panel->timing.v_active < STRIP_HEIGHT || panel->timing.h_active < BAR_COUNT) {
        return STATUS_NOT_SUPPORTED;
    }
    if (board->framebuffer == NULL ||
        board->framebuffer_size < (size_t)panel->timing.h_active * STRIP_HEIGHT) {
        return STATUS_NO_MEMORY;
    }

    cfg.format = DISPLAY_PIXFMT_L8;
    cfg.buffer = board->framebuffer;
    cfg.width  = panel->timing.h_active;
    cfg.height = STRIP_HEIGHT;
    cfg.x      = 0;
    cfg.y      = (uint16_t)((panel->timing.v_active - STRIP_HEIGHT) / 2u);
    cfg.alpha  = 255;

    strip_fill(board->framebuffer, cfg.width);
    palette_build(palette);

    st = hal_display_layer_configure(board->display, TEST_LAYER, &cfg);
    if (st == STATUS_OK) {
        st = hal_display_layer_set_palette(board->display, TEST_LAYER, palette, BAR_COUNT);
    }
    if (st == STATUS_OK) {
        st = hal_display_layer_enable(board->display, TEST_LAYER, true);
    }
    if (st != STATUS_OK) {
        return st;
    }

    s_board = board;
    s_background_index = 0;
    s_last_background_ms = hal_time_ms();
    (void)hal_display_set_background(board->display, s_backgrounds[0].rgb);

    LOG_I(TAG, "strip %ux%u at y=%u, %u bars; background changes every %u ms",
          (unsigned)cfg.width, (unsigned)cfg.height, (unsigned)cfg.y,
          (unsigned)BAR_COUNT, (unsigned)BACKGROUND_STEP_MS);
    return STATUS_OK;
}

static void display_test_frame(void)
{
    uint32_t now = hal_time_ms();

    if ((now - s_last_background_ms) >= BACKGROUND_STEP_MS) {
        s_last_background_ms = now;
        s_background_index = (s_background_index + 1u) % BACKGROUND_COUNT;
        (void)hal_display_set_background(s_board->display,
                                         s_backgrounds[s_background_index].rgb);
        LOG_I(TAG, "background: %s", s_backgrounds[s_background_index].name);
    }
}

const app_screen_t g_screen_display_test = {
    .name  = "display test pattern",
    .start = display_test_start,
    .frame = display_test_frame,
};
