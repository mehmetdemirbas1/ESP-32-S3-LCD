/*
 * PC simulator "hardware": internal interfaces between hw/sim and the
 * pc_sim port.
 *
 * Threading model. The simulator runs the real FreeRTOS kernel (POSIX port,
 * src/lib/FreeRTOS-Kernel): every osal task is a host thread, but only one
 * of them runs at a time, as on a single-core MCU. The simulated display is
 * one more FreeRTOS task (highest priority) that shows the frame buffer in an
 * SDL window about 60 times per second and signals vsync.
 *
 * Host library calls (SDL, stdio, file I/O, malloc) must not be interrupted
 * by a FreeRTOS context switch: a task switched out while it holds a host
 * library lock would deadlock the next task that needs it. Every such call
 * in hw/sim is made between sim_host_lock() and sim_host_unlock() (a FreeRTOS
 * critical section: no task switch, tick signal held back).
 *
 * Settings come from environment variables so that the entry stays shared:
 *   SIM_SCREENSHOT=<file.bmp>   save the frame buffer when the simulator exits
 *   SIM_EXIT_AFTER_MS=<n>       exit by itself after n milliseconds (automated runs)
 *   SIM_CAN_REPLAY=<file.log>   CAN bus = this candump log, replayed in real time
 *   SIM_CAN_REPLAY_LOOP=0       play the log once instead of looping
 *   SDL_VIDEODRIVER=dummy       (SDL's own) run without opening a window
 */
#ifndef HW_SIM_SIM_H
#define HW_SIM_SIM_H

#include <stdbool.h>
#include <stdint.h>

#include "port/hal_backlight.h"
#include "port/hal_can.h"
#include "port/hal_display.h"
#include "port/hal_serial.h"
#include "port/panel_desc.h"
#include "port/status.h"

extern hal_serial_t    g_sim_console;    /* sim_serial_stdio.c */
extern hal_display_t   g_sim_display;    /* sim_display_sdl.c: soft_display on an SDL window */
extern hal_backlight_t g_sim_backlight;  /* sim_backlight.c */
extern hal_can_t       g_sim_can;        /* sim_can_replay.c: candump log file */

/*
 * Creates the display task (window, 60 Hz frame clock) for `panel`.
 * Call once before osal_start().
 */
status_t sim_display_start(const panel_desc_t *panel);

/* Backlight state as the panel would show it: 0 (dark) .. 255 (full). */
uint8_t  sim_backlight_level(void);

/* Host library calls happen inside these (implemented by the pc_sim port). */
void sim_host_lock(void);
void sim_host_unlock(void);

/* Leaves the simulator (window closed, SIM_EXIT_AFTER_MS). Implemented by the port. */
_Noreturn void sim_exit(int code);

#endif /* HW_SIM_SIM_H */
