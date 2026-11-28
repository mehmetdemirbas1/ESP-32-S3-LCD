/*
 * The two display layers of the application (doc/display_layers.md):
 *
 *   APP_LAYER_BACKGROUND  full-screen image g_bg_image, scanned from Flash
 *   APP_LAYER_UI          8-bit window in RAM (APP_UI_WINDOW_*), drawn at
 *                         run time; transparent where nothing is drawn
 *
 * Settings: app_config.h.
 */
#ifndef APP_DISPLAY_LAYERS_H
#define APP_DISPLAY_LAYERS_H

#include "app_config.h"
#include "port/board.h"
#include "port/status.h"
#include "lib/gfx.h"

/* Pixel values of the UI layer for the selected transparency method. */
#if APP_UI_TRANSPARENCY == APP_UI_TRANSPARENCY_AL44
#define APP_UI_PIX_CLEAR        GFX_AL44(0, 0)
#define APP_UI_PIX(index)       GFX_AL44(15, index)        /* opaque */
#define APP_UI_PIX_HALF(index)  GFX_AL44(8, index)         /* about 50 % */
#else
#define APP_UI_PIX_CLEAR        GFX_COLOR_TRANSPARENT
#define APP_UI_PIX(index)       ((uint8_t)(index))
#define APP_UI_PIX_HALF(index)  ((uint8_t)(index))         /* no per-pixel alpha */
#endif

/*
 * Shows the background image, then clears, configures and shows the UI
 * layer and moves the display sync line to the bottom edge of the UI window.
 *
 * ui:      receives the UI layer's framebuffer (cleared to transparent).
 * palette: receives the UI palette that was loaded (GFX_L8_PALETTE_SIZE
 *          entries, valid for the life of the program). May be NULL.
 */
status_t display_layers_start(const board_t *board, gfx_surface8_t *ui, const uint32_t **palette);

#endif /* APP_DISPLAY_LAYERS_H */
