#include "hw/esp_twai_can.h"

#include <string.h>

#include "esp_attr.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_twai.h"
#include "esp_twai_onchip.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

static const char *TAG = "twai";

/* CiA 301 sample point (also port/can_timing.h). */
#define SAMPLE_POINT_PERMILLE 875u
#define MAX_FILTERS           1u /* one mask filter in single-filter mode */

typedef struct {
    esp_twai_can_config_t cfg;
    can_config_t          bus;
    twai_node_handle_t    node;
    QueueHandle_t         rx_queue;
    bool                  started;
    bool                  filter_set;
    twai_mask_filter_config_t filter;
    /* Updated in interrupt context. */
    volatile uint32_t     rx_frames;
    volatile uint32_t     rx_overruns;
    volatile uint32_t     bus_off_events;
} twai_dev_t;

static twai_dev_t s_twai;

/* --- Interrupt context ----------------------------------------------------- */

static bool IRAM_ATTR on_rx_done(twai_node_handle_t handle, const twai_rx_done_event_data_t *edata,
                                 void *user_ctx)
{
    twai_dev_t  *dev = user_ctx;
    uint8_t      data[8];
    twai_frame_t rx = { .buffer = data, .buffer_len = sizeof(data) };
    can_frame_t  frame;
    BaseType_t   woken = pdFALSE;

    (void)edata;
    if (twai_node_receive_from_isr(handle, &rx) != ESP_OK) {
        return false;
    }
    memset(&frame, 0, sizeof(frame));
    frame.timestamp_us = (uint64_t)esp_timer_get_time(); /* = hal_time_us() on this port */
    frame.id           = rx.header.id;
    frame.extended     = rx.header.ide;
    frame.rtr          = rx.header.rtr;
    frame.dlc          = (uint8_t)((rx.header.dlc > 8u) ? 8u : rx.header.dlc);
    if (!frame.rtr) {
        memcpy(frame.data, data, frame.dlc);
    }
    if (xQueueSendFromISR(dev->rx_queue, &frame, &woken) == pdTRUE) {
        dev->rx_frames++;
    } else {
        dev->rx_overruns++;
    }
    return woken == pdTRUE;
}

static bool IRAM_ATTR on_state_change(twai_node_handle_t handle,
                                      const twai_state_change_event_data_t *edata, void *user_ctx)
{
    twai_dev_t *dev = user_ctx;

    (void)handle;
    if (edata->new_sta == TWAI_ERROR_BUS_OFF) {
        dev->bus_off_events++;
    }
    return false;
}

/* --- hal_can ops -------------------------------------------------------------- */

static status_t can_init(void *ctx, const can_config_t *cfg)
{
    twai_dev_t               *dev = ctx;
    twai_onchip_node_config_t nc = {0};
    esp_err_t                 err;

    if (cfg == NULL || cfg->bitrate == 0u) {
        return STATUS_INVALID_ARG;
    }
    if (dev->node != NULL) {
        return STATUS_BUSY;
    }
    if (cfg->mode != CAN_MODE_LISTEN_ONLY && !dev->cfg.tx_enable) {
        return STATUS_NOT_SUPPORTED; /* no transmit path on this board */
    }
    if (dev->rx_queue == NULL) {
        dev->rx_queue = xQueueCreate(dev->cfg.rx_queue_length, sizeof(can_frame_t));
        if (dev->rx_queue == NULL) {
            return STATUS_NO_MEMORY;
        }
    }

    nc.io_cfg.rx                = dev->cfg.rx_gpio;
    nc.io_cfg.tx                = dev->cfg.tx_enable ? dev->cfg.tx_gpio : GPIO_NUM_NC;
    nc.io_cfg.quanta_clk_out    = GPIO_NUM_NC;
    nc.io_cfg.bus_off_indicator = GPIO_NUM_NC;
    nc.bit_timing.bitrate       = cfg->bitrate;
    nc.bit_timing.sp_permill    = SAMPLE_POINT_PERMILLE;
    nc.fail_retry_cnt           = -1;
    nc.tx_queue_depth           = dev->cfg.tx_enable ? 4u : 0u;
    nc.flags.enable_listen_only = (cfg->mode == CAN_MODE_LISTEN_ONLY) ? 1u : 0u;
    nc.flags.enable_self_test   = (cfg->mode == CAN_MODE_LOOPBACK) ? 1u : 0u;
    nc.flags.enable_loopback    = (cfg->mode == CAN_MODE_LOOPBACK) ? 1u : 0u;

    err = twai_new_node_onchip(&nc, &dev->node);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "twai_new_node_onchip: %s", esp_err_to_name(err));
        dev->node = NULL;
        return (err == ESP_ERR_INVALID_ARG) ? STATUS_INVALID_ARG : STATUS_ERROR;
    }
    dev->bus = *cfg;
    dev->filter_set = false;
    return STATUS_OK;
}

static status_t can_start(void *ctx)
{
    twai_dev_t            *dev = ctx;
    twai_event_callbacks_t cbs = { .on_rx_done = on_rx_done, .on_state_change = on_state_change };
    esp_err_t              err;

    if (dev->node == NULL) {
        return STATUS_NOT_READY;
    }
    if (dev->started) {
        return STATUS_OK;
    }
    if (dev->filter_set) {
        err = twai_node_config_mask_filter(dev->node, 0, &dev->filter);
        if (err != ESP_OK) {
            return STATUS_INVALID_ARG;
        }
    }
    err = twai_node_register_event_callbacks(dev->node, &cbs, dev);
    if (err == ESP_OK) {
        err = twai_node_enable(dev->node);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "start: %s", esp_err_to_name(err));
        return STATUS_ERROR;
    }
    dev->started = true;
    return STATUS_OK;
}

static status_t can_stop(void *ctx)
{
    twai_dev_t *dev = ctx;

    if (!dev->started) {
        return STATUS_NOT_READY;
    }
    dev->started = false;
    return (twai_node_disable(dev->node) == ESP_OK) ? STATUS_OK : STATUS_ERROR;
}

static status_t can_set_filter(void *ctx, uint8_t index, uint32_t match, uint32_t mask,
                               bool extended)
{
    twai_dev_t *dev = ctx;

    if (dev->node == NULL) {
        return STATUS_NOT_READY;
    }
    if (dev->started) {
        return STATUS_BUSY; /* before start() only */
    }
    if (index >= MAX_FILTERS) {
        return STATUS_NOT_SUPPORTED;
    }
    memset(&dev->filter, 0, sizeof(dev->filter));
    dev->filter.id     = match;
    dev->filter.mask   = mask; /* 1 = bit must match, as in hal_can.h */
    dev->filter.is_ext = extended ? 1u : 0u;
    dev->filter_set    = true;
    return STATUS_OK;
}

static status_t can_receive(void *ctx, can_frame_t *frame, uint32_t timeout_ms)
{
    twai_dev_t *dev = ctx;
    TickType_t  ticks;

    if (frame == NULL) {
        return STATUS_INVALID_ARG;
    }
    if (!dev->started) {
        return STATUS_NOT_READY;
    }
    ticks = (timeout_ms == UINT32_MAX) ? portMAX_DELAY : pdMS_TO_TICKS(timeout_ms);
    return (xQueueReceive(dev->rx_queue, frame, ticks) == pdTRUE) ? STATUS_OK : STATUS_TIMEOUT;
}

static status_t can_transmit(void *ctx, const can_frame_t *frame, uint32_t timeout_ms)
{
    twai_dev_t  *dev = ctx;
    uint8_t      data[8];
    twai_frame_t tx = {0};

    if (frame == NULL || frame->dlc > 8u) {
        return STATUS_INVALID_ARG;
    }
    if (!dev->cfg.tx_enable || dev->bus.mode == CAN_MODE_LISTEN_ONLY) {
        return STATUS_NOT_SUPPORTED;
    }
    if (!dev->started) {
        return STATUS_NOT_READY;
    }
    memcpy(data, frame->data, frame->dlc);
    tx.header.id  = frame->id;
    tx.header.ide = frame->extended;
    tx.header.rtr = frame->rtr;
    tx.header.dlc = frame->dlc;
    tx.buffer     = data;
    tx.buffer_len = frame->dlc;
    /* The driver keeps a pointer to the frame until it is sent: wait for that. */
    if (twai_node_transmit(dev->node, &tx, (int)timeout_ms) != ESP_OK ||
        twai_node_transmit_wait_all_done(dev->node, (int)timeout_ms) != ESP_OK) {
        return STATUS_TIMEOUT;
    }
    return STATUS_OK;
}

static status_t can_get_status(void *ctx, can_status_t *status)
{
    twai_dev_t        *dev = ctx;
    twai_node_status_t node;

    if (status == NULL) {
        return STATUS_INVALID_ARG;
    }
    if (dev->node == NULL) {
        return STATUS_NOT_READY;
    }
    memset(status, 0, sizeof(*status));
    if (twai_node_get_info(dev->node, &node, NULL) == ESP_OK) {
        switch (node.state) {
        case TWAI_ERROR_WARNING: status->state = CAN_BUS_ERROR_WARNING; break;
        case TWAI_ERROR_PASSIVE: status->state = CAN_BUS_ERROR_PASSIVE; break;
        case TWAI_ERROR_BUS_OFF: status->state = CAN_BUS_OFF;           break;
        default:                 status->state = CAN_BUS_ERROR_ACTIVE;  break;
        }
        status->tx_error_count = (uint8_t)((node.tx_error_count > 255u) ? 255u : node.tx_error_count);
        status->rx_error_count = (uint8_t)((node.rx_error_count > 255u) ? 255u : node.rx_error_count);
    }
    status->rx_frames      = dev->rx_frames;
    status->rx_overruns    = dev->rx_overruns;
    status->bus_off_events = dev->bus_off_events;
    return STATUS_OK;
}

static const hal_can_ops_t s_ops = {
    .init       = can_init,
    .start      = can_start,
    .stop       = can_stop,
    .set_filter = can_set_filter,
    .receive    = can_receive,
    .transmit   = can_transmit,
    .get_status = can_get_status,
};

status_t esp_twai_can_create(const esp_twai_can_config_t *cfg, hal_can_t *dev)
{
    if (cfg == NULL || dev == NULL || cfg->rx_queue_length == 0u) {
        return STATUS_INVALID_ARG;
    }
    memset(&s_twai, 0, sizeof(s_twai));
    s_twai.cfg = *cfg;
    dev->ops = &s_ops;
    dev->ctx = &s_twai;
    return STATUS_OK;
}
