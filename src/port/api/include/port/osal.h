/*
 * OS abstraction. app/ and lib/ use only this header for tasking and
 * synchronisation; the RTOS is chosen by the port. Both ports run FreeRTOS:
 * ESP-IDF's FreeRTOS (SMP, two cores) on the ESP32-S3, the FreeRTOS-Kernel
 * POSIX port (src/lib/FreeRTOS-Kernel) in the PC simulator.
 *
 * Objects are created once at start-up and never destroyed.
 *
 * Tasks created before osal_start() do not run until osal_start(), on
 * every port (on ESP-IDF the scheduler is already running when app_main()
 * starts; the port holds new tasks back until osal_start()).
 *
 * Blocking calls (mutex lock, semaphore take, queue send/receive, delays)
 * need a running task. Called before osal_start() or from an interrupt
 * they return STATUS_NOT_READY without waiting.
 */
#ifndef PORT_OSAL_H
#define PORT_OSAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "port/status.h"

#define OSAL_WAIT_FOREVER 0xFFFFFFFFu

typedef struct osal_task  *osal_task_t;
typedef struct osal_mutex *osal_mutex_t;
typedef struct osal_sem   *osal_sem_t;
typedef struct osal_queue *osal_queue_t;

typedef void (*osal_task_fn_t)(void *arg);

typedef enum {
    OSAL_PRIO_IDLE = 0,
    OSAL_PRIO_LOW,
    OSAL_PRIO_NORMAL,
    OSAL_PRIO_HIGH,
    OSAL_PRIO_REALTIME,
} osal_prio_t;

/* Kernel */
status_t osal_init(void);
void     osal_start(void); /* starts the scheduler; does not return on target */

/* Tasks. The task function must never return. */
status_t osal_task_create(osal_task_t *task, const char *name, osal_task_fn_t fn, void *arg,
                          size_t stack_bytes, osal_prio_t prio);
void     osal_delay_ms(uint32_t ms);
/*
 * Periodic delay without drift. Initialise *last_wake_ms with hal_time_ms()
 * before the loop; it is updated on each call.
 */
void     osal_delay_until_ms(uint32_t *last_wake_ms, uint32_t period_ms);

/* Mutex (recursive locking is not supported) */
status_t osal_mutex_create(osal_mutex_t *mutex);
status_t osal_mutex_lock(osal_mutex_t mutex, uint32_t timeout_ms);
status_t osal_mutex_unlock(osal_mutex_t mutex);

/* Counting semaphore; the *_from_isr variant is safe in interrupt context. */
status_t osal_sem_create(osal_sem_t *sem, uint32_t max_count, uint32_t initial_count);
status_t osal_sem_take(osal_sem_t sem, uint32_t timeout_ms);
status_t osal_sem_give(osal_sem_t sem);
status_t osal_sem_give_from_isr(osal_sem_t sem);

/* Fixed-size item queue (items are copied). */
status_t osal_queue_create(osal_queue_t *queue, size_t item_size, size_t length);
status_t osal_queue_send(osal_queue_t queue, const void *item, uint32_t timeout_ms);
status_t osal_queue_send_from_isr(osal_queue_t queue, const void *item);
status_t osal_queue_receive(osal_queue_t queue, void *item, uint32_t timeout_ms);

/* Short critical sections; calls may nest. Not for interrupt context. */
void osal_critical_enter(void);
void osal_critical_exit(void);

/* Diagnostics. A port that cannot measure something reports 0 (PC simulator). */
typedef struct {
    const char *name;
    size_t      stack_free_min_bytes; /* smallest amount of stack ever left unused */
} osal_task_info_t;

typedef struct {
    size_t heap_bytes;      /* memory pool the OS objects are allocated from */
    size_t heap_free_bytes;
} osal_mem_info_t;

/* Fills list[] with up to max tasks (OS-internal ones included); returns the number written. */
size_t osal_task_list(osal_task_info_t *list, size_t max);
void   osal_mem_info(osal_mem_info_t *info);
/*
 * Total time the CPU has spent idle, in microseconds (wraps after ~71 min:
 * use differences). CPU load over an interval = 1 - idle time / interval.
 */
uint32_t osal_idle_time_us(void);

#endif /* PORT_OSAL_H */
