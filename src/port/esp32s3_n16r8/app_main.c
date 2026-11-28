/*
 * ESP32-S3 entry. ESP-IDF has already started FreeRTOS on both cores and
 * runs app_main() in its "main" task. Same start-up sequence as every port:
 * board_init() -> osal_init() -> app_init() -> osal_start(). osal_start()
 * releases the application tasks; app_main() then returns and ESP-IDF
 * deletes the main task.
 */
#include "app/app.h"
#include "port/board.h"
#include "port/osal.h"

void app_main(void); /* called by ESP-IDF, no header */

void app_main(void)
{
    if (board_init() != STATUS_OK || osal_init() != STATUS_OK ||
        app_init(board_get()) != STATUS_OK) {
        board_fatal();
    }
    osal_start();
}
