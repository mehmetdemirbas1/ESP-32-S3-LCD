#include "display_layers.h"

#include <stddef.h>

#include "assets/bg_image.h"
#include "lib/log.h"

#define TAG "layers"

#if APP_UI_TRANSPARENCY == APP_UI_TRANSPARENCY_AL44
#define UI_FORMAT       DISPLAY_PIXFMT_AL44
#define UI_PALETTE_SIZE GFX_AL44_PALETTE_SIZE
#else
#define UI_FORMAT       DISPLAY_PIXFMT_L8
#define UI_PALETTE_SIZE GFX_L8_PALETTE_SIZE
#endif

/* Kept: ui_core builds its colour lookup from it. */
static uint32_t s_ui_palette[GFX_L8_PALETTE_SIZE];

static status_t background_start(const board_t *board)
{
    const panel_desc_t *panel = board->panel;
    const gfx_image_t  *image = &g_bg_image;
    display_layer_cfg_t cfg = {0};
    status_t            st;

    if (image->width > panel->timing.h_active || image->height > panel->timing.v_active) {
        return STATUS_INVALID_ARG;
    }

    cfg.format = image->format;
    cfg.buffer = image->pixels;
    cfg.width  = image->width;
    cfg.height = image->height;
    cfg.x      = (uint16_t)((panel->timing.h_active - image->width) / 2u);
    cfg.y      = (uint16_t)((panel->timing.v_active - image->height) / 2u);
    cfg.alpha  = 255;

    st = hal_display_layer_configure(board->display, APP_LAYER_BACKGROUND, &cfg);
    if (st == STATUS_OK && image->palette != NULL) {
        st = hal_display_layer_set_palette(board->display, APP_LAYER_BACKGROUND, image->palette,
                                           image->palette_count);
    }
    if (st == STATUS_OK) {
        st = hal_display_layer_enable(board->display, APP_LAYER_BACKGROUND, true);
    }
    return st;
}

/*
 * Every change drawn into the UI layer is reported to the display, so that
 * a software compositor (ESP32-S3, simulator) redraws exactly that area.
 */
static void ui_damage(void *ctx, int32_t x, int32_t y, int32_t width, int32_t height)
{
    (void)hal_display_layer_invalidate((hal_display_t *)ctx, APP_LAYER_UI, (uint16_t)x,
                                       (uint16_t)y, (uint16_t)width, (uint16_t)height);
}

static status_t ui_layer_start(const board_t *board, gfx_surface8_t *ui)
{
    display_layer_cfg_t cfg = {0};
    status_t            st;

    if (board->framebuffer == NULL ||
        board->framebuffer_size < (size_t)APP_UI_WINDOW_WIDTH * APP_UI_WINDOW_HEIGHT) {
        return STATUS_NO_MEMORY;
    }

    ui->pixels     = board->framebuffer;
    ui->width      = APP_UI_WINDOW_WIDTH;
    ui->height     = APP_UI_WINDOW_HEIGHT;
    ui->damage     = NULL; /* the layer is not configured yet */
    ui->damage_ctx = NULL;
    gfx_clear(ui, APP_UI_PIX_CLEAR);

    cfg.format = UI_FORMAT;
    cfg.buffer = ui->pixels;
    cfg.x      = APP_UI_WINDOW_X;
    cfg.y      = APP_UI_WINDOW_Y;
    cfg.width  = APP_UI_WINDOW_WIDTH;
    cfg.height = APP_UI_WINDOW_HEIGHT;
    cfg.alpha  = 255;
#if APP_UI_TRANSPARENCY == APP_UI_TRANSPARENCY_COLOR_KEY
    cfg.color_key_enable = true;
    cfg.color_key_rgb    = GFX_L8_COLOR_KEY_RGB;
#endif

    gfx_l8_palette(s_ui_palette);

    st = hal_display_layer_configure(board->display, APP_LAYER_UI, &cfg);
    if (st == STATUS_OK) {
        st = hal_display_layer_set_palette(board->display, APP_LAYER_UI, s_ui_palette,
                                           UI_PALETTE_SIZE);
    }
    if (st == STATUS_OK) {
        st = hal_display_layer_enable(board->display, APP_LAYER_UI, true);
    }
    if (st == STATUS_OK) {
        ui->damage     = ui_damage;
        ui->damage_ctx = board->display;
    }
    if (st == STATUS_OK) {
        /* Redraw as soon as the scan-out has passed the bottom of the window. */
        st = hal_display_set_sync_line(board->display,
                                       (uint16_t)(APP_UI_WINDOW_Y + APP_UI_WINDOW_HEIGHT));
    }
    return st;
}

status_t display_layers_start(const board_t *board, gfx_surface8_t *ui, const uint32_t **palette)
{
    status_t st;

    if (board == NULL || board->panel == NULL || ui == NULL) {
        return STATUS_INVALID_ARG;
    }

    st = background_start(board);
    if (st != STATUS_OK) {
        LOG_E(TAG, "background layer: %s", status_str(st));
        return st;
    }
    st = ui_layer_start(board, ui);
    if (st != STATUS_OK) {
        LOG_E(TAG, "ui layer: %s", status_str(st));
        return st;
    }
    if (palette != NULL) {
        *palette = s_ui_palette;
    }

    LOG_I(TAG, "background %ux%u %s from Flash; ui window %ux%u at (%u,%u), %s",
          (unsigned)g_bg_image.width, (unsigned)g_bg_image.height,
          (g_bg_image.format == DISPLAY_PIXFMT_L8) ? "L8" : "RGB565",
          (unsigned)APP_UI_WINDOW_WIDTH, (unsigned)APP_UI_WINDOW_HEIGHT,
          (unsigned)APP_UI_WINDOW_X, (unsigned)APP_UI_WINDOW_Y,
          (UI_FORMAT == DISPLAY_PIXFMT_AL44) ? "AL44" : "L8 + colour key");
    return STATUS_OK;
}
