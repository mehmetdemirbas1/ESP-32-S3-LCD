/*
 * PC simulator board: the same board_t as the ESP32-S3 port, backed by the
 * simulated hardware in src/hw/sim.
 *
 *   console   -> stdout                                 (sim_serial_stdio.c)
 *   display   -> soft_display on an SDL window          (sim_display_sdl.c)
 *   backlight -> brightness of the window               (sim_backlight.c)
 *   can       -> candump log file replay, SIM_CAN_REPLAY (sim_can_replay.c)
 */
#include "port/board.h"

#include <stdio.h>
#include <stdlib.h>

#include "panels/ht0700ei02a.h"
#include "sim.h"

/* Same size as the ESP32-S3 port: one byte per panel pixel. */
#define FRAMEBUFFER_BYTES (1024u * 600u)

static uint8_t s_framebuffer[FRAMEBUFFER_BYTES];

static const board_t s_board = {
    .name      = "PC simulator",
    .panel     = &g_panel_ht0700ei02a,
    .display   = &g_sim_display,
    .backlight = &g_sim_backlight,
    .console   = &g_sim_console,
    .can       = &g_sim_can,
    .framebuffer      = s_framebuffer,
    .framebuffer_size = FRAMEBUFFER_BYTES,
};

status_t board_init(void)
{
    /* stdout goes to a pipe in automated runs: keep log lines in order with stderr. */
    setvbuf(stdout, NULL, _IOLBF, 0);
    return sim_display_start(s_board.panel);
}

const board_t *board_get(void)
{
    return &s_board;
}

_Noreturn void board_fatal(void)
{
    fflush(stdout);
    fprintf(stderr, "board_fatal: simulator stopped\n");
    _Exit(EXIT_FAILURE); /* other threads may hold host locks: no atexit handlers */
}
