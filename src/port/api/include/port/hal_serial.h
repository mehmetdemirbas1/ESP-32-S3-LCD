/* Byte-stream interface (UART, USB CDC, host stdout, ...). */
#ifndef DRIVER_HAL_SERIAL_H
#define DRIVER_HAL_SERIAL_H

#include <stddef.h>
#include <stdint.h>

#include "port/status.h"

typedef struct {
    status_t (*init)(void *ctx, uint32_t baudrate);
    /* Blocks until all bytes are queued or the timeout expires. */
    status_t (*write)(void *ctx, const uint8_t *data, size_t len, uint32_t timeout_ms);
    /* Returns STATUS_OK with *received >= 1, or STATUS_TIMEOUT with *received == 0. */
    status_t (*read)(void *ctx, uint8_t *data, size_t max_len, size_t *received, uint32_t timeout_ms);
} hal_serial_ops_t;

typedef struct {
    const hal_serial_ops_t *ops;
    void                   *ctx;
} hal_serial_t;

#define HAL_SERIAL_CALL_(dev, fn, ...) \
    (((dev) != NULL && (dev)->ops != NULL && (dev)->ops->fn != NULL) \
         ? (dev)->ops->fn((dev)->ctx, ##__VA_ARGS__) \
         : STATUS_NOT_SUPPORTED)

static inline status_t hal_serial_init(hal_serial_t *s, uint32_t baudrate)
{ return HAL_SERIAL_CALL_(s, init, baudrate); }

static inline status_t hal_serial_write(hal_serial_t *s, const uint8_t *data, size_t len,
                                        uint32_t timeout_ms)
{ return HAL_SERIAL_CALL_(s, write, data, len, timeout_ms); }

static inline status_t hal_serial_read(hal_serial_t *s, uint8_t *data, size_t max_len,
                                       size_t *received, uint32_t timeout_ms)
{ return HAL_SERIAL_CALL_(s, read, data, max_len, received, timeout_ms); }

#endif /* DRIVER_HAL_SERIAL_H */
