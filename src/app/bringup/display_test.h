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
 */
#ifndef APP_BRINGUP_DISPLAY_TEST_H
#define APP_BRINGUP_DISPLAY_TEST_H

#include "screen.h"

extern const app_screen_t g_screen_display_test;

#endif /* APP_BRINGUP_DISPLAY_TEST_H */
