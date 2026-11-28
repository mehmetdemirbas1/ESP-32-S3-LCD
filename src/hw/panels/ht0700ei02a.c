/*
 * HTDisplay HT0700EI02A: 7.0" IPS, 1024 x 600, parallel RGB 24-bit.
 * Driver ICs: EK79001HN (source driver + timing controller), EK73215BCGA (gate).
 *
 * Timing comes from the Fitipower EK79001 datasheet Rev 1.1, section 6.8.2
 * "For 1024RGB x 600 panel" (the module datasheet has no timing table):
 *
 *                      min     typ     max
 *   DE mode   fclk     40.8    51.2    67.2   MHz (at 60 Hz)
 *             th       1114    1344    1400   DCLK
 *             tv       610     635     800    lines
 *   HV mode   thpw     1       -       140    DCLK
 *             thbp     160     160     160    DCLK  (measured from the HSYNC falling edge)
 *             thfp     16      160     216    DCLK
 *             tvpw     1       -       20     lines
 *             tvb      23      23      23     lines (measured from the VSYNC falling edge)
 *             tvfp     1       12      127    lines
 *
 * The values below satisfy both modes: the IC's back porch includes the
 * sync pulse, so back_porch here = thbp - thpw (160 - 20) and tvb - tvpw (23 - 3).
 *
 * Polarity (EK79001 pin description): HSD and VSD negative, DEN active high.
 * Sampling edge: the IC default (DCLKPOL = 0) latches data on the FALLING
 * edge. DCLKPOL is not on the module connector, so the module's strap is
 * not known; confirm on the hardware (doc/open_issues.md).
 *
 * Reset: RSTB pulse min 50 us; reset must be released at least 1 ms after VDD.
 * Power sequence: the IC datasheet gives the order (VDD, AVDD, VGL, VGH,
 * VCOM, video, backlight) but no delays between the steps; the delays
 * below are conservative choices, not datasheet figures.
 */
#include "panels/ht0700ei02a.h"

const panel_desc_t g_panel_ht0700ei02a = {
    .name             = "HT0700EI02A",
    .bits_per_channel = 8,
    .timing = {
        .h_active      = 1024,
        .h_sync        = 20,
        .h_back_porch  = 140,
        .h_front_porch = 160,   /* total 1344 */
        .v_active      = 600,
        .v_sync        = 3,
        .v_back_porch  = 20,
        .v_front_porch = 12,    /* total 635 */

        .pixel_clock_min_hz = 40800000,
        .pixel_clock_typ_hz = 51200000,
        .pixel_clock_max_hz = 67200000,

        .hsync_active_high         = false,
        .vsync_active_high         = false,
        .de_active_high            = true,
        .data_valid_on_rising_edge = false,
    },
    .power_seq = {
        .reset_pulse_ms              = 10,
        .reset_to_signals_ms         = 20,
        .signals_to_backlight_ms     = 200,  /* about 12 frames at 60 Hz */
        .backlight_to_signals_off_ms = 200,
    },
    .timing_unverified = false,
};
