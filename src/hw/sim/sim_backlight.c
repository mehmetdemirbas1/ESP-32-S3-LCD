/*
 * Simulated backlight: its state dims the window. As on the real panel
 * nothing is visible until the backlight is initialised and enabled.
 */
#include "sim.h"

static volatile bool    s_ready;
static volatile bool    s_enabled;
static volatile uint8_t s_percent;

static status_t backlight_init(void *ctx)
{
    (void)ctx;
    s_enabled = false;
    s_percent = 0;
    s_ready   = true;
    return STATUS_OK;
}

static status_t backlight_set_enabled(void *ctx, bool enabled)
{
    (void)ctx;
    if (!s_ready) {
        return STATUS_NOT_READY;
    }
    s_enabled = enabled;
    return STATUS_OK;
}

static status_t backlight_set_brightness(void *ctx, uint8_t percent)
{
    (void)ctx;
    if (!s_ready) {
        return STATUS_NOT_READY;
    }
    if (percent > 100u) {
        return STATUS_INVALID_ARG;
    }
    s_percent = percent;
    return STATUS_OK;
}

uint8_t sim_backlight_level(void)
{
    if (!s_ready || !s_enabled) {
        return 0;
    }
    return (uint8_t)(((uint32_t)s_percent * 255u) / 100u);
}

static const hal_backlight_ops_t s_ops = {
    .init           = backlight_init,
    .set_enabled    = backlight_set_enabled,
    .set_brightness = backlight_set_brightness,
};

hal_backlight_t g_sim_backlight = { .ops = &s_ops, .ctx = NULL };
