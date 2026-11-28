/* Console on stdout. There is no input: read() always times out. */
#include <stdio.h>

#include "port/osal.h"
#include "sim.h"

#define READ_POLL_MS 10u

static status_t serial_init(void *ctx, uint32_t baudrate)
{
    (void)ctx;
    (void)baudrate;
    return STATUS_OK;
}

static status_t serial_write(void *ctx, const uint8_t *data, size_t len, uint32_t timeout_ms)
{
    (void)ctx;
    (void)timeout_ms;
    if (data == NULL && len != 0u) {
        return STATUS_INVALID_ARG;
    }
    if (len != 0u) {
        sim_host_lock();
        (void)fwrite(data, 1, len, stdout);
        (void)fflush(stdout); /* visible at once in the debug console */
        sim_host_unlock();
    }
    return STATUS_OK;
}

static status_t serial_read(void *ctx, uint8_t *data, size_t max_len, size_t *received,
                            uint32_t timeout_ms)
{
    (void)ctx;
    if (data == NULL || received == NULL || max_len == 0u) {
        return STATUS_INVALID_ARG;
    }
    /* Sleep a little so that a polling caller does not spin. */
    osal_delay_ms((timeout_ms < READ_POLL_MS) ? timeout_ms : READ_POLL_MS);
    *received = 0;
    return STATUS_TIMEOUT;
}

static const hal_serial_ops_t s_ops = {
    .init  = serial_init,
    .write = serial_write,
    .read  = serial_read,
};

hal_serial_t g_sim_console = { .ops = &s_ops, .ctx = NULL };
