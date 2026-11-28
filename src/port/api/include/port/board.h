/*
 * Board description: the single hand-over point between a port and the
 * application. A device pointer is NULL when the board does not have it
 * (or its driver is not written yet); hal_* wrappers then return
 * STATUS_NOT_SUPPORTED.
 */
#ifndef PORT_BOARD_H
#define PORT_BOARD_H

#include <stddef.h>

#include "port/hal_backlight.h"
#include "port/hal_can.h"
#include "port/hal_display.h"
#include "port/hal_serial.h"
#include "port/panel_desc.h"
#include "port/status.h"

typedef struct {
    const char         *name;
    const panel_desc_t *panel;
    hal_display_t      *display;
    hal_backlight_t    *backlight;
    hal_serial_t       *console;   /* log output */
    hal_can_t          *can;       /* vehicle bus */
    /*
     * Memory reserved for display layers that live in RAM, placed and
     * cache-configured by the port so the display controller can scan it.
     * Not zeroed at start-up. NULL / 0 when the board has none.
     */
    void               *framebuffer;
    size_t              framebuffer_size;
} board_t;

/* First call in main(): MCU/OS bring-up (clocks, memory protection, ...). */
status_t       board_init(void);
const board_t *board_get(void);
/* Unrecoverable error: stop in a safe state. Never returns. */
_Noreturn void board_fatal(void);

#endif /* PORT_BOARD_H */
