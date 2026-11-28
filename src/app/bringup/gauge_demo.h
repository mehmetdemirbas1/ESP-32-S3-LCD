/*
 * LVGL demo (Todo.md, Faz 7). Selected with APP_SCREEN in app_config.h.
 *
 * The background layer shows the dials; LVGL draws on the UI layer:
 *   - a needle in each dial: speed and engine speed from vehicle_data
 *     (whatever CAN source app_config.h selects), damped
 *   - the speed as large digits between the dials, with its unit
 *   - coolant temperature and fuel level in a line of text
 *   - "--" and parked needles while a value is missing or stale
 *   - small captions (Turkish text when the project fonts are generated)
 * Everything LVGL leaves black is transparent.
 *
 * Needs the L8 + colour key UI layer (APP_UI_TRANSPARENCY_COLOR_KEY).
 */
#ifndef APP_BRINGUP_GAUGE_DEMO_H
#define APP_BRINGUP_GAUGE_DEMO_H

#include "screen.h"

extern const app_screen_t g_screen_gauge_demo;

#endif /* APP_BRINGUP_GAUGE_DEMO_H */
