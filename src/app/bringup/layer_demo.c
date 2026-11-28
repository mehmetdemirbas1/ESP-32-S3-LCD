#include "bringup/layer_demo.h"

#include <stddef.h>

#include "display_layers.h"

#define BOX_SIZE       96
#define BOX_STEP_X     5
#define BOX_STEP_Y     3
#define OUTLINE_WIDTH  2

#define PIX_OUTLINE    APP_UI_PIX(GFX_COLOR_WHITE)
#define PIX_BOX        APP_UI_PIX_HALF(GFX_COLOR_AMBER)

/* The box moves inside the outline. */
#define BOX_MIN_X OUTLINE_WIDTH
#define BOX_MIN_Y OUTLINE_WIDTH
#define BOX_MAX_X ((int32_t)APP_UI_WINDOW_WIDTH - OUTLINE_WIDTH - BOX_SIZE)
#define BOX_MAX_Y ((int32_t)APP_UI_WINDOW_HEIGHT - OUTLINE_WIDTH - BOX_SIZE)

static gfx_surface8_t s_ui;
static int32_t        s_box_x;
static int32_t        s_box_y;
static int32_t        s_step_x;
static int32_t        s_step_y;

static status_t layer_demo_start(const board_t *board)
{
    status_t st = display_layers_start(board, &s_ui, NULL);

    if (st != STATUS_OK) {
        return st;
    }

    gfx_draw_rect(&s_ui, 0, 0, s_ui.width, s_ui.height, OUTLINE_WIDTH, PIX_OUTLINE);

    s_box_x  = BOX_MIN_X;
    s_box_y  = BOX_MIN_Y;
    s_step_x = BOX_STEP_X;
    s_step_y = BOX_STEP_Y;
    gfx_fill_rect(&s_ui, s_box_x, s_box_y, BOX_SIZE, BOX_SIZE, PIX_BOX);
    return STATUS_OK;
}

static void layer_demo_frame(void)
{
    int32_t x = s_box_x + s_step_x;
    int32_t y = s_box_y + s_step_y;

    if (x < BOX_MIN_X || x > BOX_MAX_X) {
        s_step_x = -s_step_x;
        x = s_box_x + s_step_x;
    }
    if (y < BOX_MIN_Y || y > BOX_MAX_Y) {
        s_step_y = -s_step_y;
        y = s_box_y + s_step_y;
    }

    gfx_fill_rect(&s_ui, s_box_x, s_box_y, BOX_SIZE, BOX_SIZE, APP_UI_PIX_CLEAR);
    gfx_fill_rect(&s_ui, x, y, BOX_SIZE, BOX_SIZE, PIX_BOX);
    s_box_x = x;
    s_box_y = y;
}

const app_screen_t g_screen_layer_demo = {
    .name  = "two-layer demo",
    .start = layer_demo_start,
    .frame = layer_demo_frame,
};
