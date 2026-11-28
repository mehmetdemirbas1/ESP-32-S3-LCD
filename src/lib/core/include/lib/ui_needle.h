/*
 * Gauge needle: a straight line that turns around a pivot.
 *
 * Unlike a rotated lv_line or lv_image it redraws only the bounding boxes
 * of the old and the new needle position, not the whole dial area; on a
 * single-buffer display that keeps the per-frame drawing short.
 *
 * The object is a square of side 2 * length (plus the line width) whose
 * centre is the pivot: position it with lv_obj_set_pos() or
 * ui_needle_set_pivot(). Same threading rule as every LVGL call (ui_core.h).
 */
#ifndef LIB_UI_NEEDLE_H
#define LIB_UI_NEEDLE_H

#include <stdint.h>

#include "lvgl.h"

/*
 * length: pivot to tip, pixels. inner: distance from the pivot where the
 * line starts (0 = at the pivot). width: line width, pixels.
 * Returns NULL when LVGL is out of memory.
 */
lv_obj_t *ui_needle_create(lv_obj_t *parent, int32_t length, int32_t inner, int32_t width,
                           lv_color_t color);

/* Puts the pivot at (x, y) in the parent's coordinates. */
void ui_needle_set_pivot(lv_obj_t *needle, int32_t x, int32_t y);

/* Angle in tenths of a degree, clockwise, 0 = straight up (12 o'clock). */
void ui_needle_set_angle(lv_obj_t *needle, int32_t angle_decideg);

#endif /* LIB_UI_NEEDLE_H */
