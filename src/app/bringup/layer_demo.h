/*
 * Two-layer demo (Todo.md, Faz 5). Selected with APP_SCREEN in app_config.h.
 *
 *   Layer APP_LAYER_BACKGROUND: the full-screen image g_bg_image, scanned
 *   straight from Flash (no RAM).
 *
 *   Layer APP_LAYER_UI: the 8-bit window in RAM (APP_UI_WINDOW_*). It shows
 *   a white outline along its edge and a box that bounces inside it;
 *   everywhere else it is transparent and the background shows through.
 *   With APP_UI_TRANSPARENCY_AL44 the box is half transparent.
 *
 * The box is redrawn once per frame right after the scan-out has left the
 * window, so a clean, tear-free box means the vsync synchronisation works.
 */
#ifndef APP_BRINGUP_LAYER_DEMO_H
#define APP_BRINGUP_LAYER_DEMO_H

#include "screen.h"

extern const app_screen_t g_screen_layer_demo;

#endif /* APP_BRINGUP_LAYER_DEMO_H */
