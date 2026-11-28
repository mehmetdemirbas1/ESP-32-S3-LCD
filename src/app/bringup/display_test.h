/*
 * Display bring-up pattern for checking the panel wiring (Todo.md, Faz 4).
 * Selected with APP_SCREEN in app_config.h.
 *
 *   Background: cycles red, green, blue, white, black, grey (full screen,
 *   no framebuffer: shows that sync, clock and the three colour channels work).
 *
 *   Strip in the middle of the screen: 32 equal vertical bars, left to right:
 *     bars  0..7   red   data bit 0..7   (R0 darkest ... R7 brightest)
 *     bars  8..15  green data bit 0..7
 *     bars 16..23  blue  data bit 0..7
 *     bars 24..31  black, red, green, blue, yellow, cyan, magenta, white
 *   Each of the first 24 bars lights exactly one data line, so a missing,
 *   swapped or shorted wire shows up as a wrong or missing bar.
 *
 *   RGB565 boards (ESP32-S3, doc/pinout.md): the panel's low bits have no
 *   data line of their own (they are wired to copies of the top bits), so
 *   bars 0..2 (R0..R2), 8..9 (G0..G1) and 16..18 (B0..B2) stay black. Every
 *   other bar lights one ESP32-S3 data line and, through the copies, two
 *   panel inputs:
 *     bars  3..7   DATA11..DATA15 (GPIO15, 16, 17, 18, 21)
 *     bars 10..15  DATA5..DATA10  (GPIO9 .. GPIO14)
 *     bars 19..23  DATA0..DATA4   (GPIO4 .. GPIO8)
 */
#ifndef APP_BRINGUP_DISPLAY_TEST_H
#define APP_BRINGUP_DISPLAY_TEST_H

#include "screen.h"

extern const app_screen_t g_screen_display_test;

#endif /* APP_BRINGUP_DISPLAY_TEST_H */
