/* Application entry point. The application sees the hardware only through board_t. */
#ifndef APP_APP_H
#define APP_APP_H

#include "port/board.h"
#include "port/status.h"

/*
 * Called once from main() after board_init() and osal_init(), before the
 * scheduler starts: sets up logging and creates the application tasks.
 * All further work happens in those tasks.
 */
status_t app_init(const board_t *board);

#endif /* APP_APP_H */
