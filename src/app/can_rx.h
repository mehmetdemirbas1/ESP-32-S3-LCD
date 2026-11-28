/*
 * Vehicle bus reception (doc/can.md).
 *
 *   can_rx   opens the CAN source chosen in app_config.h (the board's
 *            controller, the frame generator or a log replay) in listen-only
 *            mode, decodes every frame into vehicle_data with the vehicle
 *            table, and hands it to can_log when frame logging is on
 *   can_log  (APP_CAN_LOG) writes the frames to the console in candump
 *            format, for tools/can_record.py
 */
#ifndef APP_CAN_RX_H
#define APP_CAN_RX_H

#include <stdint.h>

#include "port/board.h"
#include "port/status.h"

/* Creates the tasks. Before the scheduler starts, like app_init(). */
status_t can_rx_init(const board_t *board);

/* One status line for the monitor task: frame rate, losses, bus state. */
void can_rx_report(uint32_t elapsed_ms);

#endif /* APP_CAN_RX_H */
