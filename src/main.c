/*
 * Program entry, shared by every port.
 *
 *   ESP32-S3   app_main() calls main() (src/port/esp32s3_n16r8/app_main.c)
 *   PC sim     main() is the program entry
 */
#include "app/app.h"
#include "port/board.h"
#include "port/osal.h"

int main(void)
{
    /* Hardware, OS and application: create everything, start nothing. */
    if (board_init() != STATUS_OK || osal_init() != STATUS_OK ||
        app_init(board_get()) != STATUS_OK) {
        board_fatal();
    }

    /* Run the tasks. PC sim: never returns. ESP32-S3: returns, tasks keep running. */
    osal_start();
    return 0;
}
