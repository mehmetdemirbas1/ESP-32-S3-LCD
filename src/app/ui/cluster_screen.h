/*
 * The instrument cluster screen (Todo.md, Faz 13). Selected with APP_SCREEN
 * in app_config.h.
 *
 * Background layer (Flash, tools/make_cluster_background.py): dials, scales,
 * labels, warning lamps, the car. What moves there only changes colour:
 * the speed and rpm arcs fill segment by segment, lamps light up and the
 * open door appears, all by rewriting palette entries of the background
 * layer at the next vertical blanking (hal_display_layer_update_palette).
 *
 * UI layer (RAM window, LVGL): speed and rpm digits, trip computer,
 * odometer and trips, gear, clock, outside temperature, fuel and coolant
 * needles and values, the "door open" message.
 *
 * Every value comes from vehicle_data; a missing or stale value shows "--"
 * (arcs and needles drop to zero). At start-up the arcs sweep once and all
 * lamps light for a moment (bulb check).
 *
 * Needs the L8 + colour key UI layer (APP_UI_TRANSPARENCY_COLOR_KEY).
 */
#ifndef APP_UI_CLUSTER_SCREEN_H
#define APP_UI_CLUSTER_SCREEN_H

#include "screen.h"

extern const app_screen_t g_screen_cluster;

#endif /* APP_UI_CLUSTER_SCREEN_H */
