#include "ui/cluster_screen.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "assets/bg_image.h"
#include "assets/cluster_layout.h"
#include "display_layers.h"
#include "port/assert.h"
#include "port/hal_time.h"
#include "lib/damper.h"
#include "lib/log.h"
#include "lib/ui_core.h"
#include "lib/ui_needle.h"
#include "lib/vehicle_data.h"

#define TAG "cluster"

#if APP_UI_TRANSPARENCY == APP_UI_TRANSPARENCY_COLOR_KEY

STATIC_ASSERT(APP_UI_WINDOW_X == CLUSTER_WINDOW_X && APP_UI_WINDOW_Y == CLUSTER_WINDOW_Y &&
                  APP_UI_WINDOW_WIDTH == CLUSTER_WINDOW_W &&
                  APP_UI_WINDOW_HEIGHT == CLUSTER_WINDOW_H,
              "the background layout was drawn for another UI window");

/* Screen coordinates -> UI window coordinates */
#define WX(x) ((int32_t)(x) - CLUSTER_WINDOW_X)
#define WY(y) ((int32_t)(y) - CLUSTER_WINDOW_Y)

/* Palette slots this screen recolours: arcs, lamps, door (contiguous). */
#define PAL_ANIM_FIRST CLUSTER_PAL_SPEED_FIRST
#define PAL_ANIM_END   (CLUSTER_PAL_DOOR_FIRST + 2)
#define PAL_ANIM_COUNT (PAL_ANIM_END - PAL_ANIM_FIRST)
STATIC_ASSERT(PAL_ANIM_END <= 256, "palette has 256 entries");

#define ARC_TAU_MS       150u  /* arc fill damping */
#define NEEDLE_TAU_MS    800u  /* fuel and coolant needles move slowly */
#define SWEEP_MS         1600u /* start-up: arcs up and down */
#define BULB_CHECK_MS    1200u /* start-up: every lamp on */
#define MINI_NEEDLE_LEN  32
#define MINI_NEEDLE_IN   9
#define MINI_SWEEP       600   /* mini gauge needle range: +-60 degrees, in 0.1 degree */

#define COLOR_VALUE  0xF0F0F4u
#define COLOR_UNIT   0xA0A0A8u
#define COLOR_DOOR   0xFFC000u
#define COLOR_NEEDLE 0xF04020u

typedef enum { ANCHOR_LEFT, ANCHOR_CENTER, ANCHOR_RIGHT } anchor_t;

/* A label whose text is only handed to LVGL when it changes. */
typedef struct {
    lv_obj_t *obj;
    char      text[16];
} value_t;

static const board_t *s_board;
static uint32_t       s_pal[256];       /* background palette as last sent */
static uint32_t       s_start_ms;
static uint32_t       s_last_ms;

static damper_t s_speed_damper;
static damper_t s_rpm_damper;
static damper_t s_fuel_damper;
static damper_t s_coolant_damper;

static value_t   s_speed, s_rpm, s_inst, s_avg, s_range, s_oil, s_battery;
static value_t   s_odo, s_trip_a, s_trip_b, s_gear, s_clock, s_outside, s_fuel, s_coolant;
static lv_obj_t *s_door_text;
static lv_obj_t *s_fuel_needle;
static lv_obj_t *s_coolant_needle;

/* Which signal lights which lamp of the background (cluster_icon_t order). */
static const vehicle_signal_t s_icon_signal[CLUSTER_ICON_COUNT] = {
    [CLUSTER_ICON_TURN_LEFT]  = VEHICLE_TURN_LEFT,
    [CLUSTER_ICON_LOW_BEAM]   = VEHICLE_LOW_BEAM,
    [CLUSTER_ICON_HIGH_BEAM]  = VEHICLE_HIGH_BEAM,
    [CLUSTER_ICON_FOG]        = VEHICLE_FOG_LIGHT,
    [CLUSTER_ICON_CRUISE]     = VEHICLE_CRUISE_ACTIVE,
    [CLUSTER_ICON_SEATBELT]   = VEHICLE_SEATBELT_UNFASTENED,
    [CLUSTER_ICON_ABS]        = VEHICLE_WARN_ABS,
    [CLUSTER_ICON_BRAKE]      = VEHICLE_PARKING_BRAKE,
    [CLUSTER_ICON_AIRBAG]     = VEHICLE_WARN_AIRBAG,
    [CLUSTER_ICON_ENGINE]     = VEHICLE_WARN_ENGINE,
    [CLUSTER_ICON_GLOW_PLUG]  = VEHICLE_WARN_GLOW_PLUG,
    [CLUSTER_ICON_BATTERY]    = VEHICLE_WARN_BATTERY,
    [CLUSTER_ICON_OIL]        = VEHICLE_WARN_OIL_PRESSURE,
    [CLUSTER_ICON_TURN_RIGHT] = VEHICLE_TURN_RIGHT,
};
static const uint32_t s_icon_color[CLUSTER_ICON_COUNT] = CLUSTER_ICON_COLORS;

/* --- Values ------------------------------------------------------------------------- */

static bool get(vehicle_signal_t signal, float *value)
{
    return vehicle_data_get(signal, value) == STATUS_OK;
}

static bool is_on(vehicle_signal_t signal)
{
    float v;

    return get(signal, &v) && v >= 0.5f;
}

static int32_t round_i(float v)
{
    return (int32_t)((v >= 0.0f) ? v + 0.5f : v - 0.5f);
}

/* "1234.5" -> "1 234.5" (decimals: 0 or 1). */
static void format_grouped(char *buf, size_t size, float value, int decimals)
{
    int32_t scaled = round_i(decimals ? value * 10.0f : value);
    int32_t whole = decimals ? scaled / 10 : scaled;
    char    digits[12];
    size_t  n;
    size_t  out = 0;

    if (whole < 0) {
        whole = 0;
    }
    lv_snprintf(digits, sizeof(digits), "%d", (int)whole);
    n = strlen(digits);
    for (size_t i = 0; i < n && out + 2 < size; i++) {
        if (i != 0 && (n - i) % 3u == 0u) {
            buf[out++] = ' ';
        }
        buf[out++] = digits[i];
    }
    buf[out] = '\0';
    if (decimals) {
        lv_snprintf(buf + out, size - out, ".%d", (int)(scaled % 10));
    }
}

static void format_tenths(char *buf, size_t size, float value)
{
    int32_t t = round_i(value * 10.0f);

    if (t < 0) {
        lv_snprintf(buf, size, "-%d.%d", (int)(-t / 10), (int)(-t % 10));
    } else {
        lv_snprintf(buf, size, "%d.%d", (int)(t / 10), (int)(t % 10));
    }
}

static void value_set(value_t *v, const char *text)
{
    if (strcmp(v->text, text) != 0) {
        lv_strlcpy(v->text, text, sizeof(v->text));
        lv_label_set_text(v->obj, v->text);
    }
}

/* --- LVGL objects ----------------------------------------------------------------- */

/*
 * A label anchored at screen point (x, y): x is its left edge, centre or
 * right edge, y the vertical centre of its digits. The anchor holds when
 * the text changes width.
 */
static lv_obj_t *label_at(const lv_font_t *font, uint32_t color, anchor_t anchor, int32_t x,
                          int32_t y, const char *text)
{
    lv_obj_t           *label = lv_label_create(lv_screen_active());
    lv_font_glyph_dsc_t g;
    int32_t             cap = lv_font_get_line_height(font) / 2;
    int32_t             top;

    if (lv_font_get_glyph_dsc(font, &g, '0', 0)) {
        cap = (int32_t)g.box_h + g.ofs_y;
    }
    /* Line top = baseline - (line height - base line); digits sit on the baseline. */
    top = WY(y) + cap / 2 - (lv_font_get_line_height(font) - font->base_line);

    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_label_set_text(label, text);
    switch (anchor) {
    case ANCHOR_LEFT:
        lv_obj_align(label, LV_ALIGN_TOP_LEFT, WX(x), top);
        break;
    case ANCHOR_RIGHT:
        lv_obj_align(label, LV_ALIGN_TOP_RIGHT, WX(x) - CLUSTER_WINDOW_W, top);
        break;
    default:
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(label, LV_ALIGN_TOP_MID, WX(x) - CLUSTER_WINDOW_W / 2, top);
        break;
    }
    return label;
}

static void value_create(value_t *v, const lv_font_t *font, anchor_t anchor, int32_t x, int32_t y)
{
    lv_strlcpy(v->text, "--", sizeof(v->text));
    v->obj = label_at(font, COLOR_VALUE, anchor, x, y, v->text);
}

static lv_obj_t *mini_needle(int32_t x, int32_t y)
{
    lv_obj_t *needle = ui_needle_create(lv_screen_active(), MINI_NEEDLE_LEN, MINI_NEEDLE_IN, 3,
                                        lv_color_hex(COLOR_NEEDLE));

    if (needle != NULL) {
        ui_needle_set_pivot(needle, WX(x), WY(y));
        ui_needle_set_angle(needle, -MINI_SWEEP);
    }
    return needle;
}

static status_t widgets_create(void)
{
    value_create(&s_speed, UI_FONT_BIG, ANCHOR_CENTER, CLUSTER_SPEED_X, CLUSTER_SPEED_Y);
    value_create(&s_rpm, UI_FONT_BIG, ANCHOR_CENTER, CLUSTER_RPM_X, CLUSTER_RPM_Y);

    s_door_text = label_at(UI_FONT_TEXT, COLOR_DOOR, ANCHOR_CENTER, CLUSTER_DOOR_TEXT_X,
                           CLUSTER_DOOR_TEXT_Y, UI_CORE_CUSTOM_FONTS ? "KAPI AÇIK" : "KAPI ACIK");
    lv_obj_set_hidden(s_door_text, true);

    value_create(&s_inst, UI_FONT_VALUE, ANCHOR_RIGHT, CLUSTER_INST_X, CLUSTER_INST_Y);
    value_create(&s_avg, UI_FONT_VALUE, ANCHOR_RIGHT, CLUSTER_AVG_X, CLUSTER_AVG_Y);
    (void)label_at(UI_FONT_SMALL, COLOR_UNIT, ANCHOR_LEFT, CLUSTER_INST_X + 4, CLUSTER_INST_Y, "L/100");
    (void)label_at(UI_FONT_SMALL, COLOR_UNIT, ANCHOR_LEFT, CLUSTER_AVG_X + 4, CLUSTER_AVG_Y, "L/100");
    value_create(&s_range, UI_FONT_VALUE, ANCHOR_RIGHT, CLUSTER_RANGE_X, CLUSTER_RANGE_Y);
    (void)label_at(UI_FONT_SMALL, COLOR_UNIT, ANCHOR_LEFT, CLUSTER_RANGE_X + 4, CLUSTER_RANGE_Y, "km");
    value_create(&s_oil, UI_FONT_VALUE, ANCHOR_CENTER, CLUSTER_OIL_X, CLUSTER_OIL_Y);
    value_create(&s_battery, UI_FONT_VALUE, ANCHOR_RIGHT, CLUSTER_BATTERY_X, CLUSTER_BATTERY_Y);
    (void)label_at(UI_FONT_SMALL, COLOR_UNIT, ANCHOR_LEFT, CLUSTER_BATTERY_X + 4, CLUSTER_BATTERY_Y, "V");

    value_create(&s_odo, UI_FONT_VALUE, ANCHOR_RIGHT, CLUSTER_ODO_X, CLUSTER_ODO_Y);
    value_create(&s_trip_a, UI_FONT_VALUE, ANCHOR_RIGHT, CLUSTER_TRIP_A_X, CLUSTER_TRIP_A_Y);
    value_create(&s_trip_b, UI_FONT_VALUE, ANCHOR_RIGHT, CLUSTER_TRIP_B_X, CLUSTER_TRIP_B_Y);

    value_create(&s_gear, UI_FONT_DIGITS, ANCHOR_CENTER, CLUSTER_GEAR_X, CLUSTER_GEAR_Y);
    value_create(&s_clock, UI_FONT_VALUE, ANCHOR_CENTER, CLUSTER_CLOCK_X, CLUSTER_CLOCK_Y);
    value_create(&s_outside, UI_FONT_VALUE, ANCHOR_LEFT, CLUSTER_OUTSIDE_X, CLUSTER_OUTSIDE_Y);
    value_create(&s_fuel, UI_FONT_VALUE, ANCHOR_CENTER, CLUSTER_FUEL_TEXT_X, CLUSTER_FUEL_TEXT_Y);
    value_create(&s_coolant, UI_FONT_VALUE, ANCHOR_CENTER, CLUSTER_COOLANT_TEXT_X,
                 CLUSTER_COOLANT_TEXT_Y);

    s_fuel_needle = mini_needle(CLUSTER_FUEL_X, CLUSTER_FUEL_Y);
    s_coolant_needle = mini_needle(CLUSTER_COOLANT_X, CLUSTER_COOLANT_Y);
    if (s_fuel_needle == NULL || s_coolant_needle == NULL) {
        return STATUS_NO_MEMORY;
    }
    return STATUS_OK;
}

/* --- Background palette animation ------------------------------------------------- */

static uint32_t mix(uint32_t a, uint32_t b, uint32_t t256)
{
    uint32_t out = 0;

    for (uint32_t shift = 0; shift <= 16u; shift += 8u) {
        uint32_t ca = (a >> shift) & 0xFFu;
        uint32_t cb = (b >> shift) & 0xFFu;

        out |= ((ca * (256u - t256) + cb * t256) >> 8) << shift;
    }
    return out;
}

/* Fills `count` arc segments up to value / max; the leading segment partly. */
static void arc_colors(uint32_t *out, uint32_t count, float value, float max, float redline)
{
    float lit = (max > 0.0f) ? value / max * (float)count : 0.0f;

    for (uint32_t k = 0; k < count; k++) {
        float    f = lit - (float)k;
        bool     red = ((float)k + 0.5f) / (float)count * max >= redline;
        uint32_t off = red ? CLUSTER_ARC_REDLINE_OFF : CLUSTER_ARC_OFF;

        f = (f < 0.0f) ? 0.0f : (f > 1.0f) ? 1.0f : f;
        out[k] = mix(off, CLUSTER_ARC_ON, (uint32_t)(f * 256.0f));
    }
}

static void palette_update(float speed, float rpm, bool bulb_check)
{
    uint32_t want[PAL_ANIM_COUNT];
    uint32_t lo = PAL_ANIM_COUNT;
    uint32_t hi = 0;

    arc_colors(&want[CLUSTER_PAL_SPEED_FIRST - PAL_ANIM_FIRST], CLUSTER_PAL_SPEED_COUNT, speed,
               (float)CLUSTER_SPEED_MAX, (float)CLUSTER_SPEED_MAX + 1.0f);
    arc_colors(&want[CLUSTER_PAL_RPM_FIRST - PAL_ANIM_FIRST], CLUSTER_PAL_RPM_COUNT, rpm,
               (float)CLUSTER_RPM_MAX, (float)CLUSTER_RPM_REDLINE);

    for (uint32_t i = 0; i < CLUSTER_ICON_COUNT; i++) {
        uint32_t core = (bulb_check || is_on(s_icon_signal[i])) ? s_icon_color[i] : CLUSTER_ICON_OFF;
        uint32_t slot = CLUSTER_PAL_ICON_FIRST + 2u * i - PAL_ANIM_FIRST;

        want[slot] = core;
        want[slot + 1u] = mix(0, core, (CLUSTER_ICON_EDGE_PERCENT * 256u) / 100u);
    }
    {
        uint32_t core = is_on(VEHICLE_DOOR_OPEN) ? CLUSTER_DOOR_ON : 0u;
        uint32_t slot = CLUSTER_PAL_DOOR_FIRST - PAL_ANIM_FIRST;

        want[slot] = core;
        want[slot + 1u] = mix(0, core, (CLUSTER_ICON_EDGE_PERCENT * 256u) / 100u);
    }

    for (uint32_t i = 0; i < PAL_ANIM_COUNT; i++) {
        if (want[i] != s_pal[PAL_ANIM_FIRST + i]) {
            if (i < lo) {
                lo = i;
            }
            hi = i + 1u;
        }
    }
    if (lo < hi) {
        memcpy(&s_pal[PAL_ANIM_FIRST + lo], &want[lo], (hi - lo) * sizeof(uint32_t));
        (void)hal_display_layer_update_palette(s_board->display, APP_LAYER_BACKGROUND,
                                               (uint16_t)(PAL_ANIM_FIRST + lo), &want[lo],
                                               (uint16_t)(hi - lo));
    }
}

/* --- Screen ----------------------------------------------------------------------- */

static status_t cluster_start(const board_t *board)
{
    gfx_surface8_t  ui;
    const uint32_t *palette = NULL;
    status_t        st;

    s_board = board;
    st = display_layers_start(board, &ui, &palette);
    if (st != STATUS_OK) {
        return st;
    }
    if (g_bg_image.palette == NULL || g_bg_image.palette_count < PAL_ANIM_END) {
        LOG_E(TAG, "background is not the cluster image (APP_BG_FORMAT must be l8)");
        return STATUS_NOT_SUPPORTED;
    }
    memcpy(s_pal, g_bg_image.palette, g_bg_image.palette_count * sizeof(uint32_t));

    st = ui_core_init(&ui, palette);
    if (st != STATUS_OK) {
        LOG_E(TAG, "ui_core: %s", status_str(st));
        return st;
    }
    st = widgets_create();
    if (st != STATUS_OK) {
        return st;
    }

    damper_init(&s_speed_damper, ARC_TAU_MS);
    damper_init(&s_rpm_damper, ARC_TAU_MS);
    damper_init(&s_fuel_damper, NEEDLE_TAU_MS);
    damper_init(&s_coolant_damper, NEEDLE_TAU_MS);
    s_start_ms = s_last_ms = hal_time_ms();
    return STATUS_OK;
}

/* 0 -> 1 -> 0 over SWEEP_MS. */
static float sweep(uint32_t t_ms)
{
    uint32_t half = SWEEP_MS / 2u;

    return (t_ms < half) ? (float)t_ms / (float)half : (float)(SWEEP_MS - t_ms) / (float)half;
}

static void update_arcs(uint32_t t_ms, uint32_t dt_ms)
{
    float speed = 0.0f;
    float rpm = 0.0f;
    char  text[16];

    if (t_ms < SWEEP_MS) {
        speed = sweep(t_ms) * (float)CLUSTER_SPEED_MAX;
        rpm = sweep(t_ms) * (float)CLUSTER_RPM_MAX;
        damper_reset(&s_speed_damper, speed);
        damper_reset(&s_rpm_damper, rpm);
        value_set(&s_speed, ""); /* digits appear after the sweep */
        value_set(&s_rpm, "");
    } else {
        bool have_speed = get(VEHICLE_SPEED, &speed);
        bool have_rpm = get(VEHICLE_ENGINE_RPM, &rpm);

        if (have_speed) {
            lv_snprintf(text, sizeof(text), "%d", (int)round_i(speed));
            value_set(&s_speed, text);
        } else {
            value_set(&s_speed, "--");
            speed = 0.0f;
        }
        if (have_rpm) {
            format_tenths(text, sizeof(text), rpm / 1000.0f);
            value_set(&s_rpm, text);
        } else {
            value_set(&s_rpm, "--");
            rpm = 0.0f;
        }
        speed = damper_update(&s_speed_damper, speed, dt_ms);
        rpm = damper_update(&s_rpm_damper, rpm, dt_ms);
    }
    palette_update(speed, rpm, t_ms < BULB_CHECK_MS);
}

/* Sets `v` from `signal` with fmt(value) or "--". */
static void show(value_t *v, vehicle_signal_t signal, void (*fmt)(char *, size_t, float))
{
    float value;
    char  text[16];

    if (get(signal, &value)) {
        fmt(text, sizeof(text), value);
        value_set(v, text);
    } else {
        value_set(v, "--");
    }
}

static void fmt_int(char *b, size_t n, float v)      { lv_snprintf(b, n, "%d", (int)round_i(v)); }
static void fmt_degree(char *b, size_t n, float v)   { lv_snprintf(b, n, "%d°", (int)round_i(v)); }
static void fmt_celsius(char *b, size_t n, float v)  { lv_snprintf(b, n, "%d°C", (int)round_i(v)); }
static void fmt_percent(char *b, size_t n, float v)  { lv_snprintf(b, n, "%%%d", (int)round_i(v)); }
static void fmt_km(char *b, size_t n, float v)       { format_grouped(b, n, v, 0); }
static void fmt_trip(char *b, size_t n, float v)     { format_grouped(b, n, v, 1); }

static void fmt_clock(char *b, size_t n, float v)
{
    int32_t minutes = round_i(v);

    lv_snprintf(b, n, "%02d:%02d", (int)((minutes / 60) % 24), (int)(minutes % 60));
}

static void fmt_gear(char *b, size_t n, float v)
{
    int32_t gear = round_i(v);

    if (gear < 0) {
        lv_strlcpy(b, "R", n);
    } else if (gear == 0) {
        lv_strlcpy(b, "N", n);
    } else {
        lv_snprintf(b, n, "%d", (int)gear);
    }
}

static void update_mini_gauge(lv_obj_t *needle, damper_t *damper, vehicle_signal_t signal,
                              float min, float max, uint32_t dt_ms)
{
    float v = min;
    float f;

    if (!get(signal, &v)) {
        v = min;
    }
    f = (damper_update(damper, v, dt_ms) - min) / (max - min);
    f = (f < 0.0f) ? 0.0f : (f > 1.0f) ? 1.0f : f;
    ui_needle_set_angle(needle, -MINI_SWEEP + (int32_t)(f * 2.0f * MINI_SWEEP));
}

static void cluster_frame(void)
{
    uint32_t now = hal_time_ms();
    uint32_t dt_ms = now - s_last_ms;
    uint32_t t_ms = now - s_start_ms;

    s_last_ms = now;
    update_arcs(t_ms, dt_ms);

    show(&s_inst, VEHICLE_FUEL_CONSUMPTION, format_tenths);
    show(&s_avg, VEHICLE_FUEL_CONSUMPTION_AVG, format_tenths);
    show(&s_range, VEHICLE_RANGE, fmt_int);
    show(&s_oil, VEHICLE_OIL_TEMP, fmt_degree);
    show(&s_battery, VEHICLE_BATTERY_VOLTAGE, format_tenths);
    show(&s_odo, VEHICLE_ODOMETER, fmt_km);
    show(&s_trip_a, VEHICLE_TRIP_A, fmt_trip);
    show(&s_trip_b, VEHICLE_TRIP_B, fmt_trip);
    show(&s_gear, VEHICLE_GEAR, fmt_gear);
    show(&s_clock, VEHICLE_TIME_OF_DAY, fmt_clock);
    show(&s_outside, VEHICLE_OUTSIDE_TEMP, fmt_celsius);
    show(&s_fuel, VEHICLE_FUEL_LEVEL, fmt_percent);
    show(&s_coolant, VEHICLE_COOLANT_TEMP, fmt_celsius);

    update_mini_gauge(s_fuel_needle, &s_fuel_damper, VEHICLE_FUEL_LEVEL, 0.0f, 100.0f, dt_ms);
    update_mini_gauge(s_coolant_needle, &s_coolant_damper, VEHICLE_COOLANT_TEMP,
                      (float)CLUSTER_COOLANT_MIN, (float)CLUSTER_COOLANT_MAX, dt_ms);

    if (is_on(VEHICLE_DOOR_OPEN) != !lv_obj_is_hidden(s_door_text)) {
        lv_obj_set_hidden(s_door_text, !is_on(VEHICLE_DOOR_OPEN));
    }

    ui_core_process();
}

#else /* AL44 UI layer: ui_core writes L8 pixels, so this screen cannot run */

static status_t cluster_start(const board_t *board)
{
    (void)board;
    LOG_E(TAG, "needs APP_UI_TRANSPARENCY_COLOR_KEY");
    return STATUS_NOT_SUPPORTED;
}

static void cluster_frame(void)
{
}

#endif

const app_screen_t g_screen_cluster = {
    .name  = "instrument cluster",
    .start = cluster_start,
    .frame = cluster_frame,
};
