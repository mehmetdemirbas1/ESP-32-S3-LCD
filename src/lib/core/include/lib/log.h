/*
 * Levelled text log over a hal_serial device. Silent when no console exists.
 * Safe to call from several tasks; from an interrupt only on a fatal path.
 */
#ifndef LIB_LOG_H
#define LIB_LOG_H

#include <stddef.h>

#include "port/attr.h"
#include "port/hal_serial.h"
#include "port/status.h"

typedef enum {
    LOG_LEVEL_ERROR = 0,
    LOG_LEVEL_WARN,
    LOG_LEVEL_INFO,
    LOG_LEVEL_DEBUG,
} log_level_t;

void log_init(hal_serial_t *console, log_level_t max_level);
void log_set_level(log_level_t max_level);
/* Stop locking: call before logging from a fatal-error path (assert hook, fault). */
void log_panic(void);
void log_write(log_level_t level, const char *tag, const char *fmt, ...) ATTR_PRINTF(3, 4);
/*
 * Writes text as it is (no prefix, no line end added) as one piece with
 * respect to log lines: data streams that share the console (CAN frame log)
 * use it. Returns STATUS_TIMEOUT when the console stayed busy and the text
 * was dropped or cut.
 */
status_t log_raw(const char *text, size_t len);

#define LOG_E(tag, ...) log_write(LOG_LEVEL_ERROR, tag, __VA_ARGS__)
#define LOG_W(tag, ...) log_write(LOG_LEVEL_WARN,  tag, __VA_ARGS__)
#define LOG_I(tag, ...) log_write(LOG_LEVEL_INFO,  tag, __VA_ARGS__)
#define LOG_D(tag, ...) log_write(LOG_LEVEL_DEBUG, tag, __VA_ARGS__)

#endif /* LIB_LOG_H */
