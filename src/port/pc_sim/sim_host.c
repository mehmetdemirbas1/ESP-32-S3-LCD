/*
 * Glue between the simulated hardware (src/hw/sim) and FreeRTOS on the host:
 * critical sections around host library calls, leaving the process, and
 * the kernel hooks.
 */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "FreeRTOS.h"
#include "port/board.h"
#include "sim.h"
#include "task.h"

void sim_host_lock(void)
{
    /* Before the scheduler runs there is only the main thread. */
    if (xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED) {
        taskENTER_CRITICAL();
    }
}

void sim_host_unlock(void)
{
    if (xTaskGetSchedulerState() != taskSCHEDULER_NOT_STARTED) {
        taskEXIT_CRITICAL();
    }
}

_Noreturn void sim_exit(int code)
{
    fflush(stdout);
    fflush(stderr);
    _Exit(code); /* task threads never end: leave the process at once */
}

/* --- FreeRTOS hooks ------------------------------------------------------ */

void vApplicationIdleHook(void);
void vApplicationIdleHook(void)
{
    /* Nothing to do: give the host core back instead of spinning. */
    usleep(1000);
}

void vApplicationMallocFailedHook(void);
void vApplicationMallocFailedHook(void)
{
    fprintf(stderr, "FATAL: FreeRTOS heap exhausted (configTOTAL_HEAP_SIZE)\n");
    board_fatal();
}
