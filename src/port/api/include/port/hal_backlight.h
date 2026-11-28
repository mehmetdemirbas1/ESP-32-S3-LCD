/* Backlight interface: on/off and brightness. */
#ifndef DRIVER_HAL_BACKLIGHT_H
#define DRIVER_HAL_BACKLIGHT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "port/status.h"

typedef struct {
    status_t (*init)(void *ctx);
    status_t (*set_enabled)(void *ctx, bool enabled);
    status_t (*set_brightness)(void *ctx, uint8_t percent); /* 0..100 */
} hal_backlight_ops_t;

typedef struct {
    const hal_backlight_ops_t *ops;
    void                      *ctx;
} hal_backlight_t;

#define HAL_BACKLIGHT_CALL_(dev, fn, ...) \
    (((dev) != NULL && (dev)->ops != NULL && (dev)->ops->fn != NULL) \
         ? (dev)->ops->fn((dev)->ctx, ##__VA_ARGS__) \
         : STATUS_NOT_SUPPORTED)

static inline status_t hal_backlight_init(hal_backlight_t *b)
{ return HAL_BACKLIGHT_CALL_(b, init); }

static inline status_t hal_backlight_set_enabled(hal_backlight_t *b, bool enabled)
{ return HAL_BACKLIGHT_CALL_(b, set_enabled, enabled); }

static inline status_t hal_backlight_set_brightness(hal_backlight_t *b, uint8_t percent)
{ return HAL_BACKLIGHT_CALL_(b, set_brightness, percent); }

#endif /* DRIVER_HAL_BACKLIGHT_H */
