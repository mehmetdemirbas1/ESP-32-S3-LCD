/*
 * PC simulator entry. Same start-up sequence as every port:
 * board_init() -> osal_init() -> app_init() -> osal_start().
 * osal_start() runs the FreeRTOS scheduler and never returns; the
 * simulator ends through sim_exit() (window closed, SIM_EXIT_AFTER_MS).
 */
#include "app/app.h"
#include "port/board.h"
#include "port/osal.h"

int main(void)
{
    if (board_init() != STATUS_OK || osal_init() != STATUS_OK ||
        app_init(board_get()) != STATUS_OK) {
        board_fatal();
    }

    osal_start();

    /* Only reached if the scheduler could not start. */
    board_fatal();
}
