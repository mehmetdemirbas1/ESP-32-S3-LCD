#include "lib/ui_needle.h"

#include <math.h>
#include <stddef.h>

#define DECIDEG_TO_RAD (3.14159265f / 1800.0f)

/* Kept in the object's user data; allocated once from the LVGL pool. */
typedef struct {
    int32_t    length;
    int32_t    inner;
    int32_t    width;
    int32_t    size;          /* side of the square object */
    lv_color_t color;
    int32_t    angle_decideg;
    /* Line ends relative to the pivot, for the current angle. */
    int32_t    start_x;
    int32_t    start_y;
    int32_t    tip_x;
    int32_t    tip_y;
} needle_t;

static void pivot_get(const lv_obj_t *obj, int32_t *x, int32_t *y)
{
    lv_area_t coords;

    lv_obj_get_coords(obj, &coords);
    *x = (coords.x1 + coords.x2 + 1) / 2;
    *y = (coords.y1 + coords.y2 + 1) / 2;
}

static void ends_update(needle_t *needle)
{
    float angle = (float)needle->angle_decideg * DECIDEG_TO_RAD;
    float dx = sinf(angle);   /* 0 = up, clockwise; screen y grows downwards */
    float dy = -cosf(angle);

    needle->start_x = (int32_t)lroundf(dx * (float)needle->inner);
    needle->start_y = (int32_t)lroundf(dy * (float)needle->inner);
    needle->tip_x   = (int32_t)lroundf(dx * (float)needle->length);
    needle->tip_y   = (int32_t)lroundf(dy * (float)needle->length);
}

/* Marks the screen area covered by the line in its current position as dirty. */
static void line_invalidate(lv_obj_t *obj, const needle_t *needle)
{
    lv_area_t area;
    int32_t   px;
    int32_t   py;
    int32_t   margin = needle->width / 2 + 2; /* half width, round ends, anti-aliasing */

    pivot_get(obj, &px, &py);
    area.x1 = px + LV_MIN(needle->start_x, needle->tip_x) - margin;
    area.x2 = px + LV_MAX(needle->start_x, needle->tip_x) + margin;
    area.y1 = py + LV_MIN(needle->start_y, needle->tip_y) - margin;
    area.y2 = py + LV_MAX(needle->start_y, needle->tip_y) + margin;
    (void)lv_obj_invalidate_area(obj, &area);
}

static void draw_event_cb(lv_event_t *e)
{
    lv_obj_t          *obj = lv_event_get_target_obj(e);
    const needle_t    *needle = lv_obj_get_user_data(obj);
    lv_layer_t        *layer = lv_event_get_layer(e);
    lv_draw_line_dsc_t dsc;
    int32_t            px;
    int32_t            py;

    if (needle == NULL || layer == NULL) {
        return;
    }
    pivot_get(obj, &px, &py);

    lv_draw_line_dsc_init(&dsc);
    dsc.color       = needle->color;
    dsc.width       = needle->width;
    dsc.round_start = 1;
    dsc.round_end   = 1;
    dsc.p1.x        = px + needle->start_x;
    dsc.p1.y        = py + needle->start_y;
    dsc.p2.x        = px + needle->tip_x;
    dsc.p2.y        = py + needle->tip_y;
    lv_draw_line(layer, &dsc);
}

lv_obj_t *ui_needle_create(lv_obj_t *parent, int32_t length, int32_t inner, int32_t width,
                           lv_color_t color)
{
    lv_obj_t *obj;
    needle_t *needle = lv_malloc(sizeof(*needle));
    int32_t   size = 2 * (length + width / 2 + 2);

    if (needle == NULL) {
        return NULL;
    }
    obj = lv_obj_create(parent);
    if (obj == NULL) {
        lv_free(needle);
        return NULL;
    }

    needle->length        = length;
    needle->inner         = inner;
    needle->width         = width;
    needle->size          = size;
    needle->color         = color;
    needle->angle_decideg = 0;
    ends_update(needle);

    lv_obj_set_user_data(obj, needle);
    lv_obj_set_scrollable(obj, false);
    lv_obj_set_clickable(obj, false);
    lv_obj_set_size(obj, size, size);
    lv_obj_add_event_cb(obj, draw_event_cb, LV_EVENT_DRAW_MAIN, NULL);
    return obj;
}

void ui_needle_set_pivot(lv_obj_t *obj, int32_t x, int32_t y)
{
    const needle_t *needle = lv_obj_get_user_data(obj);

    /* Not lv_obj_get_width(): the size is only applied at the next layout pass. */
    if (needle != NULL) {
        lv_obj_set_pos(obj, x - needle->size / 2, y - needle->size / 2);
    }
}

void ui_needle_set_angle(lv_obj_t *obj, int32_t angle_decideg)
{
    needle_t *needle = lv_obj_get_user_data(obj);
    int32_t   old_tip_x;
    int32_t   old_tip_y;

    if (needle == NULL || needle->angle_decideg == angle_decideg) {
        return;
    }
    old_tip_x = needle->tip_x;
    old_tip_y = needle->tip_y;

    line_invalidate(obj, needle);            /* where the line was */
    needle->angle_decideg = angle_decideg;
    ends_update(needle);
    if (needle->tip_x != old_tip_x || needle->tip_y != old_tip_y) {
        line_invalidate(obj, needle);        /* where it is now */
    }
}
