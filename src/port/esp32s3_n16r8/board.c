/*
 * ESP32-S3-WROOM-1 N16R8 board with the HT0700EI02A panel (doc/hardware.md).
 *
 *   console   -> ESP-IDF stdout: UART0 + USB Serial/JTAG    (hw/esp_console.h)
 *   display   -> LCD_CAM RGB565 + software layer compositor (hw/esp_rgb_panel.h)
 *   backlight -> none: constant-current driver, always on
 *   can       -> TWAI controller, listen-only               (hw/esp_twai_can.h)
 */
#include "port/board.h"

#include <stdio.h>

#include "board_config.h"
#include "board_pins.h"
#include "esp_heap_caps.h"
#include "esp_system.h"
#include "hw/esp_console.h"
#include "hw/esp_rgb_panel.h"
#include "hw/esp_twai_can.h"
#include "panels/ht0700ei02a.h"

static hal_display_t s_display;
static hal_can_t     s_can;
static board_t       s_board = {
    .name      = "ESP32-S3-WROOM-1 N16R8 + HT0700EI02A",
    .panel     = &g_panel_ht0700ei02a,
    .display   = &s_display,
    .backlight = NULL,
    .console   = &g_esp_console,
    .can       = &s_can,
};

status_t board_init(void)
{
    const esp_rgb_panel_config_t lcd = {
        .pclk_gpio       = BOARD_LCD_PCLK_GPIO,
        .hsync_gpio      = BOARD_LCD_HSYNC_GPIO,
        .vsync_gpio      = BOARD_LCD_VSYNC_GPIO,
        .de_gpio         = BOARD_LCD_DE_GPIO,
        .reset_gpio      = BOARD_LCD_RESET_GPIO,
        .data_gpio       = BOARD_LCD_DATA_GPIOS,
        .pclk_hz         = BOARD_LCD_PCLK_HZ,
        .pclk_active_neg = BOARD_LCD_PCLK_ACTIVE_NEG,
        .bounce_lines    = BOARD_LCD_BOUNCE_LINES,
    };
    const esp_twai_can_config_t can = {
        .rx_gpio         = BOARD_CAN_RX_GPIO,
        .tx_gpio         = BOARD_CAN_TX_GPIO,
        .tx_enable       = BOARD_CAN_TX_ENABLE != 0,
        .rx_queue_length = BOARD_CAN_RX_QUEUE_LENGTH,
    };
    status_t st;

    /* Display layers drawn by the application: PSRAM, allocated once. */
    s_board.framebuffer = heap_caps_calloc(1, BOARD_FRAMEBUFFER_BYTES,
                                           MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (s_board.framebuffer == NULL) {
        printf("board: no PSRAM for the layer framebuffer\n");
        return STATUS_NO_MEMORY;
    }
    s_board.framebuffer_size = BOARD_FRAMEBUFFER_BYTES;

    st = esp_rgb_panel_create(&lcd, &s_display);
    if (st == STATUS_OK) {
        st = esp_twai_can_create(&can, &s_can);
    }
    return st;
}

const board_t *board_get(void)
{
    return &s_board;
}

_Noreturn void board_fatal(void)
{
    /* Prints the reason and a backtrace, then restarts (CONFIG_ESP_SYSTEM_PANIC). */
    esp_system_abort("board_fatal");
}
