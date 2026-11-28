#include "lib/log.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>

#include "port/hal_time.h"
#include "port/osal.h"

#define LOG_LINE_MAX        160u
#define LOG_TX_TIMEOUT_MS   50u
#define LOG_LOCK_TIMEOUT_MS 100u

static hal_serial_t *s_console;
static log_level_t   s_max_level = LOG_LEVEL_INFO;
static osal_mutex_t  s_mutex;   /* keeps lines of different tasks from interleaving */
static bool          s_panic;

void log_init(hal_serial_t *console, log_level_t max_level)
{
    s_console   = console;
    s_max_level = max_level;
    if (s_mutex == NULL) {
        (void)osal_mutex_create(&s_mutex); /* on failure the log works unlocked */
    }
}

void log_set_level(log_level_t max_level)
{
    s_max_level = max_level;
}

void log_panic(void)
{
    s_panic = true;
}

/* One piece of output, not interleaved with other writers. */
static status_t console_write(const char *text, size_t len)
{
    status_t st = STATUS_OK;
    bool     locked = false;

    if (s_mutex != NULL && !s_panic) {
        st = osal_mutex_lock(s_mutex, LOG_LOCK_TIMEOUT_MS);
        if (st == STATUS_OK) {
            locked = true;
        } else if (st != STATUS_NOT_READY) {
            return STATUS_TIMEOUT; /* console held by another task for too long: drop it */
        }
        /* STATUS_NOT_READY: no task context (start-up, interrupt): write unlocked. */
    }

    st = hal_serial_write(s_console, (const uint8_t *)text, len, LOG_TX_TIMEOUT_MS);

    if (locked) {
        (void)osal_mutex_unlock(s_mutex);
    }
    return st;
}

void log_write(log_level_t level, const char *tag, const char *fmt, ...)
{
    static const char level_char[] = { 'E', 'W', 'I', 'D' };
    char    line[LOG_LINE_MAX];
    va_list args;
    int     n;
    size_t  len;

    if (s_console == NULL || level > s_max_level) {
        return;
    }

    n = snprintf(line, sizeof(line), "[%8lu] %c %s: ",
                 (unsigned long)hal_time_ms(), level_char[level], tag);
    if (n < 0) {
        return;
    }
    len = (size_t)n < sizeof(line) ? (size_t)n : sizeof(line) - 1u;

    va_start(args, fmt);
    n = vsnprintf(line + len, sizeof(line) - len, fmt, args);
    va_end(args);
    if (n > 0) {
        len += (size_t)n;
    }

    /* Keep room for CR LF; an over-long message is truncated. */
    if (len > sizeof(line) - 2u) {
        len = sizeof(line) - 2u;
    }
    line[len++] = '\r';
    line[len++] = '\n';

    (void)console_write(line, len);
}

status_t log_raw(const char *text, size_t len)
{
    if (s_console == NULL) {
        return STATUS_NOT_SUPPORTED;
    }
    if (text == NULL) {
        return STATUS_INVALID_ARG;
    }
    return console_write(text, len);
}
