/*
 * CAN frames as text in the candump log format (Linux can-utils):
 *
 *   (1699999999.123456) can0 123#DEADBEEF
 *   (0000000012.500000) can0 18FEF100#0102030405060708   29-bit ID: 8 hex digits
 *   (0000000012.600000) can0 123#R                       remote frame
 *
 * The same files are read by can-utils (canplayer), python-can, SavvyCAN
 * and our own tools (tools/can_record.py, tools/can_log2c.py, the PC
 * simulator's replay). The time is the frame's timestamp_us.
 */
#ifndef LIB_CAN_LOG_H
#define LIB_CAN_LOG_H

#include <stddef.h>

#include "port/hal_can.h"

/* Longest line can_log_format() writes, line end and terminating NUL included. */
#define CAN_LOG_LINE_MAX 64u

/*
 * Writes one line ending in "\n" into buf (NUL-terminated) and returns its
 * length without the NUL; 0 when buf is too small or an argument is bad.
 * iface: interface name written in the line ("can0").
 */
size_t can_log_format(const can_frame_t *frame, const char *iface, char *buf, size_t size);

#endif /* LIB_CAN_LOG_H */
