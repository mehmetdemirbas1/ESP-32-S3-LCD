/*
 * FreeRTOS kernel configuration of the PC simulator (FreeRTOS-Kernel POSIX
 * port, src/lib/FreeRTOS-Kernel/portable/ThirdParty/GCC/Posix).
 * Only the port sees FreeRTOS; app/ and lib/ use port/osal.h.
 *
 * Differences from the target that the application may notice (doc/simulator.md):
 *   - one core (the ESP32-S3 has two);
 *   - task stacks are host thread stacks: stack sizes are not checked and
 *     the monitor shows 0 for "stack free";
 *   - no CPU load figure (the POSIX port has no microsecond run-time clock).
 */
#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

#include <stddef.h>
#include <stdint.h>

#include "port/assert.h"

/* --- Scheduler ------------------------------------------------------------ */
#define configTICK_RATE_HZ                      1000u
#define configTICK_TYPE_WIDTH_IN_BITS           TICK_TYPE_WIDTH_32_BITS
#define configUSE_PREEMPTION                    1
#define configUSE_TIME_SLICING                  1
#define configUSE_PORT_OPTIMISED_TASK_SELECTION 0
#define configUSE_TICKLESS_IDLE                 0
#define configIDLE_SHOULD_YIELD                 1
#define configMAX_PRIORITIES                    5   /* one per osal_prio_t level */
#define configMAX_TASK_NAME_LEN                 12
/* Words. The POSIX port keeps only its thread record on this stack. */
#define configMINIMAL_STACK_SIZE                64

/* --- Kernel objects ------------------------------------------------------- */
#define configUSE_TASK_NOTIFICATIONS            1
#define configUSE_MUTEXES                       1
#define configUSE_RECURSIVE_MUTEXES             0
#define configUSE_COUNTING_SEMAPHORES           1
#define configUSE_QUEUE_SETS                    0
#define configUSE_TIMERS                        0
#define configUSE_CO_ROUTINES                   0
#define configQUEUE_REGISTRY_SIZE               0
#define configENABLE_BACKWARD_COMPATIBILITY     0

/* --- Memory (heap_4, a static array: no host malloc from tasks) ----------- */
#define configSUPPORT_DYNAMIC_ALLOCATION        1
#define configSUPPORT_STATIC_ALLOCATION         0
#define configTOTAL_HEAP_SIZE                   ((size_t)(1024u * 1024u))
#define configAPPLICATION_ALLOCATED_HEAP        0

/* --- Hooks and diagnostics (port/pc_sim/sim_host.c) ----------------------- */
#define configUSE_IDLE_HOOK                     1   /* sleeps, so the idle task does not spin a host core */
#define configUSE_TICK_HOOK                     0
#define configUSE_MALLOC_FAILED_HOOK            1
#define configCHECK_FOR_STACK_OVERFLOW          0   /* host thread stacks */
#define configUSE_TRACE_FACILITY                1   /* task list for the monitor */
#define configGENERATE_RUN_TIME_STATS           0

/* port/common/osal_freertos.c: report 0 for "stack free" (see above). */
#define OSAL_PORT_STACK_UNMEASURED              1

/* Kept in Release builds too: kernel misuse must never go unnoticed. */
#define configASSERT(x) \
    do { if (!(x)) { assert_fail(__FILE__, __LINE__, #x); } } while (0)

/* --- Optional API --------------------------------------------------------- */
#define INCLUDE_vTaskDelay                      1
#define INCLUDE_xTaskDelayUntil                 1
#define INCLUDE_vTaskSuspend                    1   /* needed to block without timeout */
#define INCLUDE_vTaskDelete                     1
#define INCLUDE_vTaskPrioritySet                0
#define INCLUDE_uxTaskPriorityGet               0
#define INCLUDE_xTaskGetSchedulerState          1
#define INCLUDE_xTaskGetCurrentTaskHandle       1   /* used by the POSIX port */
#define INCLUDE_xTaskGetIdleTaskHandle          1
#define INCLUDE_uxTaskGetStackHighWaterMark     1

#endif /* FREERTOS_CONFIG_H */
