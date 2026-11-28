#include "hw/esp_console.h"

#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define READ_POLL_MS 10u

static status_t console_init(void *ctx, uint32_t baudrate)
{
    (void)ctx;
    (void)baudrate; /* set by sdkconfig (CONFIG_ESP_CONSOLE_UART_BAUDRATE) */
    return STATUS_OK;
}

static status_t console_write(void *ctx, const uint8_t *data, size_t len, uint32_t timeout_ms)
{
    (void)ctx;
    (void)timeout_ms;
    if (data == NULL && len != 0u) {
        return STATUS_INVALID_ARG;
    }
    if (len != 0u) {
        /* stdout is locked by newlib: lines from several tasks do not mix. */
        if (fwrite(data, 1, len, stdout) != len) {
            return STATUS_TIMEOUT;
        }
        (void)fflush(stdout);
    }
    return STATUS_OK;
}

static status_t console_read(void *ctx, uint8_t *data, size_t max_len, size_t *received,
                             uint32_t timeout_ms)
{
    (void)ctx;
    if (data == NULL || received == NULL || max_len == 0u) {
        return STATUS_INVALID_ARG;
    }
    /* No console input is used yet: behave like an idle line. */
    vTaskDelay(pdMS_TO_TICKS((timeout_ms < READ_POLL_MS) ? timeout_ms : READ_POLL_MS));
    *received = 0;
    return STATUS_TIMEOUT;
}

static const hal_serial_ops_t s_ops = {
    .init  = console_init,
    .write = console_write,
    .read  = console_read,
};

hal_serial_t g_esp_console = { .ops = &s_ops, .ctx = NULL };
