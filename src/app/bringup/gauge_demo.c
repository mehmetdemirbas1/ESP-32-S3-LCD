#include "bringup/gauge_demo.h"

#include <stddef.h>

#include "display_layers.h"
#include "port/hal_time.h"
#include "lib/damper.h"
#include "lib/log.h"
#include "lib/ui_core.h"
#include "lib/ui_needle.h"
#include "lib/vehicle_data.h"

#define TAG "gaugedemo"

#if APP_UI_TRANSPARENCY == APP_UI_TRANSPARENCY_COLOR_KEY

/*
 * Dial centres of the placeholder background (tools/make_demo_background.py)
 * in UI window coordinates: screen (262,300) and (762,300) minus the window origin.
 */
#define DIAL_LEFT_X    (262 - (int32_t)APP_UI_WINDOW_X)
#define DIAL_RIGHT_X   (762 - (int32_t)APP_UI_WINDOW_X)
#define DIAL_Y         (300 - (int32_t)APP_UI_WINDOW_Y)
#define CENTER_X       ((int32_t)APP_UI_WINDOW_WIDTH / 2)

#define NEEDLE_LENGTH  112
#define NEEDLE_INNER   14
#define NEEDLE_WIDTH   5
#define HUB_SIZE       18

/* Needle sweep: -120 .. +120 degrees around 12 o'clock, in tenths of a degree. */
#define SWEEP_MIN      (-1200)
#define SWEEP_RANGE    2400

#define SPEED_MAX_KMH  220.0f
#define RPM_MAX        7000.0f

/* Needle time constant: smooth, but still follows a hard acceleration closely. */
#define NEEDLE_TAU_MS  120u

/* Shown instead of a number while the value is missing or stale. */
#define NO_VALUE       (-1000)

/* The built-in fallback fonts have no Turkish letters. */
#if UI_CORE_CUSTOM_FONTS
#define TEXT_SPEED_CAPTION "HIZ"
#define TEXT_RPM_CAPTION   "DEVİR x1000"
#define TEXT_COOLANT       "Motor sıcaklığı"
#define TEXT_FUEL          "Yakıt"
#define TEXT_DEGREE        "°C"
#else
#define TEXT_SPEED_CAPTION "HIZ"
#define TEXT_RPM_CAPTION   "DEVIR x1000"
#define TEXT_COOLANT       "Motor"
#define TEXT_FUEL          "Yakit"
#define TEXT_DEGREE        " C"
#endif

static lv_obj_t *s_speed_needle;
static lv_obj_t *s_rpm_needle;
static lv_obj_t *s_speed_label;
static lv_obj_t *s_footer_label;
static damper_t  s_speed_damper;
static damper_t  s_rpm_damper;
static uint32_t  s_last_frame_ms;
static int32_t   s_speed_shown = NO_VALUE - 1;
static int32_t   s_coolant_shown = NO_VALUE - 1;
static int32_t   s_fuel_shown = NO_VALUE - 1;

/* Rounded value of a fresh signal, NO_VALUE when it is missing or stale. */
static int32_t value_or_none(vehicle_signal_t signal)
{
    float v;

    if (vehicle_data_get(signal, &v) != STATUS_OK) {
        return NO_VALUE;
    }
    return (int32_t)((v >= 0.0f) ? v + 0.5f : v - 0.5f);
}

/* Needle angle for a value in 0..max; a missing value parks the needle at 0. */
static int32_t needle_angle(vehicle_signal_t signal, float max, damper_t *damper, uint32_t dt_ms)
{
    float v = 0.0f;

    if (vehicle_data_get(signal, &v) != STATUS_OK || v < 0.0f) {
        v = 0.0f;
    }
    if (v > max) {
        v = max;
    }
    v = damper_update(damper, v, dt_ms);
    return SWEEP_MIN + (int32_t)(v * (float)SWEEP_RANGE / max);
}

static void hub_create(lv_obj_t *parent, int32_t x, int32_t y)
{
    lv_obj_t *hub = lv_obj_create(parent);

    lv_obj_set_scrollable(hub, false);
    lv_obj_set_size(hub, HUB_SIZE, HUB_SIZE);
    lv_obj_set_pos(hub, x - HUB_SIZE / 2, y - HUB_SIZE / 2);
    lv_obj_set_style_radius(hub, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(hub, lv_color_hex(0xA0A0A0), 0);
    lv_obj_set_style_bg_opa(hub, LV_OPA_COVER, 0);
}

static lv_obj_t *label_create(lv_obj_t *parent, const lv_font_t *font, lv_color_t color,
                              int32_t center_x, int32_t y, const char *text)
{
    lv_obj_t *label = lv_label_create(parent);

    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, color, 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(label, text);
    /* Centre horizontally on center_x whatever the text width becomes. */
    lv_obj_align(label, LV_ALIGN_TOP_MID, center_x - CENTER_X, y);
    return label;
}

static status_t gauge_demo_start(const board_t *board)
{
    gfx_surface8_t  ui;
    const uint32_t *palette = NULL;
    lv_obj_t       *screen;
    status_t        st;

    st = display_layers_start(board, &ui, &palette);
    if (st != STATUS_OK) {
        return st;
    }
    st = ui_core_init(&ui, palette);
    if (st != STATUS_OK) {
        LOG_E(TAG, "ui_core: %s", status_str(st));
        return st;
    }
    screen = lv_screen_active();

    s_speed_needle = ui_needle_create(screen, NEEDLE_LENGTH, NEEDLE_INNER, NEEDLE_WIDTH,
                                      lv_color_hex(0xFFB000));
    s_rpm_needle   = ui_needle_create(screen, NEEDLE_LENGTH, NEEDLE_INNER, NEEDLE_WIDTH,
                                      lv_color_hex(0xFF2020));
    if (s_speed_needle == NULL || s_rpm_needle == NULL) {
        return STATUS_NO_MEMORY;
    }
    ui_needle_set_pivot(s_speed_needle, DIAL_LEFT_X, DIAL_Y);
    ui_needle_set_pivot(s_rpm_needle, DIAL_RIGHT_X, DIAL_Y);
    ui_needle_set_angle(s_speed_needle, SWEEP_MIN);
    ui_needle_set_angle(s_rpm_needle, SWEEP_MIN);
    hub_create(screen, DIAL_LEFT_X, DIAL_Y);
    hub_create(screen, DIAL_RIGHT_X, DIAL_Y);

    /* Captions inside the dials, below the hub. */
    (void)label_create(screen, UI_FONT_SMALL, lv_color_hex(0xB0B8C8), DIAL_LEFT_X, DIAL_Y + 60,
                       TEXT_SPEED_CAPTION);
    (void)label_create(screen, UI_FONT_SMALL, lv_color_hex(0xB0B8C8), DIAL_RIGHT_X, DIAL_Y + 60,
                       TEXT_RPM_CAPTION);

    /* Between the dials: speed digits, unit, a line of text. */
    s_speed_label = label_create(screen, UI_FONT_DIGITS, lv_color_white(), CENTER_X, 96, "--");
    (void)label_create(screen, UI_FONT_TEXT, lv_color_hex(0x00E0FF), CENTER_X, 156, "km/h");
    s_footer_label = label_create(screen, UI_FONT_SMALL, lv_color_hex(0xB0B8C8), CENTER_X, 286, "");

    damper_init(&s_speed_damper, NEEDLE_TAU_MS);
    damper_init(&s_rpm_damper, NEEDLE_TAU_MS);
    damper_reset(&s_speed_damper, 0.0f);
    damper_reset(&s_rpm_damper, 0.0f);
    s_last_frame_ms = hal_time_ms();

    return STATUS_OK;
}

static void footer_update(void)
{
    int32_t coolant = value_or_none(VEHICLE_COOLANT_TEMP);
    int32_t fuel = value_or_none(VEHICLE_FUEL_LEVEL);
    char    coolant_text[8] = "--";
    char    fuel_text[8] = "--";

    if (coolant == s_coolant_shown && fuel == s_fuel_shown) {
        return;
    }
    s_coolant_shown = coolant;
    s_fuel_shown = fuel;
    if (coolant != NO_VALUE) {
        lv_snprintf(coolant_text, sizeof(coolant_text), "%d", (int)coolant);
    }
    if (fuel != NO_VALUE) {
        lv_snprintf(fuel_text, sizeof(fuel_text), "%d", (int)fuel);
    }
    lv_label_set_text_fmt(s_footer_label, "%s %s%s  -  %s %%%s", TEXT_COOLANT, coolant_text,
                          TEXT_DEGREE, TEXT_FUEL, fuel_text);
}

static void gauge_demo_frame(void)
{
    uint32_t now = hal_time_ms();
    uint32_t dt_ms = now - s_last_frame_ms;
    int32_t  speed = value_or_none(VEHICLE_SPEED);

    s_last_frame_ms = now;
    ui_needle_set_angle(s_speed_needle,
                        needle_angle(VEHICLE_SPEED, SPEED_MAX_KMH, &s_speed_damper, dt_ms));
    ui_needle_set_angle(s_rpm_needle,
                        needle_angle(VEHICLE_ENGINE_RPM, RPM_MAX, &s_rpm_damper, dt_ms));

    if (speed != s_speed_shown) {
        s_speed_shown = speed;
        if (speed == NO_VALUE) {
            lv_label_set_text(s_speed_label, "--");
        } else {
            lv_label_set_text_fmt(s_speed_label, "%d", (int)speed);
        }
    }
    footer_update();

    ui_core_process();
}

#else /* AL44 UI layer: ui_core writes L8 pixels, so this screen cannot run */

static status_t gauge_demo_start(const board_t *board)
{
    (void)board;
    LOG_E(TAG, "needs APP_UI_TRANSPARENCY_COLOR_KEY");
    return STATUS_NOT_SUPPORTED;
}

static void gauge_demo_frame(void)
{
}

#endif

const app_screen_t g_screen_gauge_demo = {
    .name  = "LVGL gauge demo",
    .start = gauge_demo_start,
    .frame = gauge_demo_frame,
};
