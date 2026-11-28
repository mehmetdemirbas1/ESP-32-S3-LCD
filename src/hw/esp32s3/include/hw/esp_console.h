/*
 * Console of the ESP32-S3 port: the ESP-IDF standard output, which goes to
 * UART0 (the USB-UART bridge port of the dev board) and, as a secondary
 * console, to the chip's own USB Serial/JTAG port (sdkconfig.defaults).
 * Shared with ESP-IDF's own log output.
 */
#ifndef HW_ESP_CONSOLE_H
#define HW_ESP_CONSOLE_H

#include "port/hal_serial.h"

extern hal_serial_t g_esp_console;

#endif /* HW_ESP_CONSOLE_H */
