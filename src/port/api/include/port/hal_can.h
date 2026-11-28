/*
 * Classic CAN interface. A "CAN device" may be a real controller, a log
 * replay source or a simulator; upper layers cannot tell the difference.
 * Vehicle-specific knowledge (IDs, signals) never appears at this level.
 */
#ifndef PORT_HAL_CAN_H
#define PORT_HAL_CAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "port/status.h"

typedef struct {
    uint64_t timestamp_us; /* reception time, hal_time_us() time base */
    uint32_t id;           /* 11-bit or 29-bit identifier */
    bool     extended;
    bool     rtr;
    uint8_t  dlc;          /* 0..8 */
    uint8_t  data[8];
} can_frame_t;

typedef enum {
    CAN_MODE_LISTEN_ONLY = 0, /* never drives the bus, not even ACK */
    CAN_MODE_NORMAL,
    CAN_MODE_LOOPBACK,        /* internal loopback for bench tests; pins untouched */
} can_mode_t;

typedef struct {
    uint32_t   bitrate; /* bit/s, e.g. 125000, 250000, 500000 */
    can_mode_t mode;
} can_config_t;

typedef enum {
    CAN_BUS_ERROR_ACTIVE = 0,
    CAN_BUS_ERROR_WARNING,
    CAN_BUS_ERROR_PASSIVE,
    CAN_BUS_OFF,
} can_bus_state_t;

typedef struct {
    can_bus_state_t state;
    uint8_t         tx_error_count;
    uint8_t         rx_error_count;
    uint32_t        rx_frames;      /* frames delivered to receive() callers' queue */
    uint32_t        rx_overruns;    /* frames lost: controller FIFO or receive queue full */
    uint32_t        bus_off_events; /* times the controller went bus-off (never in listen-only) */
} can_status_t;

typedef struct {
    status_t (*init)(void *ctx, const can_config_t *cfg);
    status_t (*start)(void *ctx);
    status_t (*stop)(void *ctx);
    /*
     * Accept frames where (id & mask) == (match & mask) and the ID type
     * matches `extended`. With no filter set, everything is accepted; the
     * first set_filter() call replaces that. Call before start().
     */
    status_t (*set_filter)(void *ctx, uint8_t index, uint32_t match, uint32_t mask, bool extended);
    /* Returns STATUS_TIMEOUT when no frame arrived in time. */
    status_t (*receive)(void *ctx, can_frame_t *frame, uint32_t timeout_ms);
    /*
     * Returns STATUS_NOT_SUPPORTED in listen-only mode, and whenever the port
     * was built without a transmit path.
     */
    status_t (*transmit)(void *ctx, const can_frame_t *frame, uint32_t timeout_ms);
    status_t (*get_status)(void *ctx, can_status_t *status);
} hal_can_ops_t;

typedef struct {
    const hal_can_ops_t *ops;
    void                *ctx;
} hal_can_t;

#define HAL_CAN_CALL_(dev, fn, ...) \
    (((dev) != NULL && (dev)->ops != NULL && (dev)->ops->fn != NULL) \
         ? (dev)->ops->fn((dev)->ctx, ##__VA_ARGS__) \
         : STATUS_NOT_SUPPORTED)

static inline status_t hal_can_init(hal_can_t *c, const can_config_t *cfg)
{ return HAL_CAN_CALL_(c, init, cfg); }

static inline status_t hal_can_start(hal_can_t *c)
{ return HAL_CAN_CALL_(c, start); }

static inline status_t hal_can_stop(hal_can_t *c)
{ return HAL_CAN_CALL_(c, stop); }

static inline status_t hal_can_set_filter(hal_can_t *c, uint8_t index, uint32_t match,
                                          uint32_t mask, bool extended)
{ return HAL_CAN_CALL_(c, set_filter, index, match, mask, extended); }

static inline status_t hal_can_receive(hal_can_t *c, can_frame_t *frame, uint32_t timeout_ms)
{ return HAL_CAN_CALL_(c, receive, frame, timeout_ms); }

static inline status_t hal_can_transmit(hal_can_t *c, const can_frame_t *frame,
                                        uint32_t timeout_ms)
{ return HAL_CAN_CALL_(c, transmit, frame, timeout_ms); }

static inline status_t hal_can_get_status(hal_can_t *c, can_status_t *status)
{ return HAL_CAN_CALL_(c, get_status, status); }

#endif /* PORT_HAL_CAN_H */
