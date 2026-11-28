/*
 * ESP32-S3 TWAI controller (classic CAN, ESP-IDF esp_driver_twai) as a
 * hal_can device.
 *
 * The bus is only listened to unless the board enables a transmit path:
 * with tx_enable = false the TX pin is not even connected to the
 * controller, and only CAN_MODE_LISTEN_ONLY can be started (the controller
 * then never drives the bus, not even ACK).
 */
#ifndef HW_ESP_TWAI_CAN_H
#define HW_ESP_TWAI_CAN_H

#include <stdbool.h>
#include <stdint.h>

#include "port/hal_can.h"
#include "port/status.h"

typedef struct {
    int      rx_gpio;
    int      tx_gpio;          /* used only when tx_enable is true */
    bool     tx_enable;        /* bench networks only, never in the car */
    uint32_t rx_queue_length;  /* frames waiting for receive() */
} esp_twai_can_config_t;

/* Fills *dev. Nothing touches the hardware until hal_can_init(). */
status_t esp_twai_can_create(const esp_twai_can_config_t *cfg, hal_can_t *dev);

#endif /* HW_ESP_TWAI_CAN_H */
