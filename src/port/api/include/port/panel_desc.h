/*
 * MCU-independent description of a parallel RGB panel.
 * A display port (LTDC, SDL, ...) is configured from this struct only,
 * so supporting a new panel means adding one new descriptor in panels/.
 */
#ifndef PORT_PANEL_DESC_H
#define PORT_PANEL_DESC_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    /* Horizontal values in pixel clocks, vertical values in lines. */
    uint16_t h_active;
    uint16_t h_sync;
    uint16_t h_back_porch;
    uint16_t h_front_porch;
    uint16_t v_active;
    uint16_t v_sync;
    uint16_t v_back_porch;
    uint16_t v_front_porch;

    /* 0 means "not specified". */
    uint32_t pixel_clock_min_hz;
    uint32_t pixel_clock_typ_hz;
    uint32_t pixel_clock_max_hz;

    bool hsync_active_high;
    bool vsync_active_high;
    bool de_active_high;
    bool data_valid_on_rising_edge; /* panel samples data on the rising DCLK edge */
} panel_timing_t;

typedef struct {
    uint16_t reset_pulse_ms;          /* RES low time */
    uint16_t reset_to_signals_ms;     /* RES release -> video signals running */
    uint16_t signals_to_backlight_ms; /* stable video -> backlight on */
    uint16_t backlight_to_signals_off_ms; /* backlight off -> video signals stopped */
} panel_power_seq_t;

typedef struct {
    const char       *name;
    uint8_t           bits_per_channel; /* 8 = RGB888, 6 = RGB666 */
    panel_timing_t    timing;
    panel_power_seq_t power_seq;
    /* True while some timing values are estimates not yet confirmed from a datasheet. */
    bool              timing_unverified;
} panel_desc_t;

static inline uint32_t panel_h_total(const panel_desc_t *p)
{
    return (uint32_t)p->timing.h_active + p->timing.h_sync +
           p->timing.h_back_porch + p->timing.h_front_porch;
}

static inline uint32_t panel_v_total(const panel_desc_t *p)
{
    return (uint32_t)p->timing.v_active + p->timing.v_sync +
           p->timing.v_back_porch + p->timing.v_front_porch;
}

/* Refresh rate in millihertz for a given pixel clock. */
static inline uint32_t panel_refresh_mhz(const panel_desc_t *p, uint32_t pixel_clock_hz)
{
    uint64_t total = (uint64_t)panel_h_total(p) * panel_v_total(p);
    return total ? (uint32_t)(((uint64_t)pixel_clock_hz * 1000u) / total) : 0u;
}

#endif /* PORT_PANEL_DESC_H */
