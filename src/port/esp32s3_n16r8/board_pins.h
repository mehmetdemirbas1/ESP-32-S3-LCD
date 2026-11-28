/*
 * Pin assignment of the ESP32-S3-WROOM-1 N16R8 board. The ONLY place in the
 * project where GPIO numbers are written. Source: doc/pinout.md (wiring
 * done and checked by the user) and doc/wiring.md.
 *
 * Pins that must stay free on the N16R8 module:
 *   GPIO19/20  USB D-/D+ (USB Serial/JTAG console, flashing)
 *   GPIO35..37 octal PSRAM (internal to the module)
 *   GPIO43/44  UART0 TX/RX (console through the USB-UART bridge)
 *   GPIO0/3/45/46 strapping pins
 */
#ifndef BOARD_PINS_H
#define BOARD_PINS_H

/* --- HT0700EI02A panel, RGB565 (doc/pinout.md) ------------------------------ */

#define BOARD_LCD_PCLK_GPIO   38  /* FPC 18, panel P37 DCLK */
#define BOARD_LCD_HSYNC_GPIO  1   /* FPC 44, panel P11 */
#define BOARD_LCD_VSYNC_GPIO  2   /* FPC 45, panel P10 */
#define BOARD_LCD_DE_GPIO     47  /* FPC 46, panel P9 */
#define BOARD_LCD_RESET_GPIO  39  /* FPC 11, panel P44 RES, active low, 10k pull-up */

/*
 * DATA0..DATA15 of the LCD_CAM RGB565 bus. Each data line drives the top
 * bits of a panel channel; the panel's low bits are wired to copies of the
 * top bits (RGB565 -> RGB888 bit replication, done in the wiring).
 */
#define BOARD_LCD_DATA_GPIOS {                                          \
    /* B0..B4 -> panel B3..B7 (B0..B2 = copies of B3..B5)  */ 4, 5, 6, 7, 8, \
    /* G0..G5 -> panel G2..G7 (G0..G1 = copies of G4..G5)  */ 9, 10, 11, 12, 13, 14, \
    /* R0..R4 -> panel R3..R7 (R0..R2 = copies of R3..R5)  */ 15, 16, 17, 18, 21 \
}

/*
 * Not driven by the ESP32-S3 (fixed on the adapter, doc/pinout.md):
 *   MODE  10k pull-up (DE mode)       L/R   10k pull-up
 *   U/D   10k pull-down               DITHB 10k pull-up
 *   Backlight: 200 mA constant-current LED driver, always on (no GPIO).
 */

/* --- CAN transceiver ------------------------------------------------------------ */

/*
 * NOT IN doc/pinout.md YET: the CAN transceiver is not wired. These are free
 * pins proposed for it (doc/open_issues.md); confirm before connecting.
 * The TX pin is only used when BOARD_CAN_TX_ENABLE is 1.
 */
#define BOARD_CAN_RX_GPIO     41
#define BOARD_CAN_TX_GPIO     42

#endif /* BOARD_PINS_H */
