/* Tunable settings of the ESP32-S3 N16R8 port. Pins are in board_pins.h. */
#ifndef BOARD_CONFIG_H
#define BOARD_CONFIG_H

/*
 * RGB pixel clock in Hz (0 = the panel's typical 51.2 MHz).
 *
 * The frame buffer is in PSRAM (octal, 80 MHz): the LCD_CAM fetches about
 * 2 bytes per pixel clock through the bounce buffers, and the PSRAM is
 * shared with the CPU. About 20 MHz is the safe range for 16-bit pixels;
 * the panel then refreshes at 21 MHz / (1344 x 635) = about 24.6 Hz
 * (below the EK79001's 60 Hz figure, like the STM32 bring-up's 25 MHz).
 * Raise it step by step while watching for a shifted / torn picture.
 */
#define BOARD_LCD_PCLK_HZ          21000000u

/*
 * Data edge: -1 = from the panel description (data valid on the falling
 * edge), 0 = data changes on the rising edge, 1 = on the falling edge.
 * The panel's DCLK edge strap is not known (doc/open_issues.md): if the
 * picture shows sparkling pixels, try the other value.
 */
#define BOARD_LCD_PCLK_ACTIVE_NEG  (-1)

/* Lines per bounce buffer (2 x 1024 x 10 x 2 bytes = 40 KB internal RAM). Must divide 600. */
#define BOARD_LCD_BOUNCE_LINES     10u

/*
 * Memory for display layers the application draws into (board_t.framebuffer):
 * one byte per panel pixel, in PSRAM.
 */
#define BOARD_FRAMEBUFFER_BYTES    (1024u * 600u)

/*
 * CAN transmit path. 0 = the TX pin is not connected to the controller:
 * only listen-only mode exists (doc/can.md). Set to 1 only for a bench
 * network, never in the car.
 */
#define BOARD_CAN_TX_ENABLE        0

/* Received frames waiting for the application (24 bytes each). */
#define BOARD_CAN_RX_QUEUE_LENGTH  64u

#endif /* BOARD_CONFIG_H */
