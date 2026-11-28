/*
 * osal on FreeRTOS, shared by every port of this project:
 *
 *   ESP_PLATFORM   ESP-IDF's FreeRTOS (SMP, two cores). The scheduler is
 *                  already running when app_main() starts, so tasks created
 *                  before osal_start() wait at a start gate until then.
 *                  Stack sizes are in bytes (ESP-IDF's StackType_t is a byte).
 *   otherwise      FreeRTOS-Kernel (src/lib/FreeRTOS-Kernel) with the port's
 *                  FreeRTOSConfig.h; osal_start() starts the scheduler.
 *
 * Handles are the FreeRTOS handles behind opaque pointers. Objects are
 * created at start-up and never deleted (project rule: no allocation at
 * run time).
 */
#include "port/osal.h"

#include <stdbool.h>
#include <string.h>

#include "port/assert.h"
#include "port/hal_time.h"

#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#else
#include "FreeRTOS.h"
#include "queue.h"
#include "semphr.h"
#include "task.h"
#endif

#define TASK_LIST_MAX 20u

#ifdef ESP_PLATFORM
/*
 * osal priority -> FreeRTOS priority. ESP-IDF's own tasks run higher
 * (esp_timer 22, ipc 24): application tasks stay below them.
 */
static const UBaseType_t s_prio_map[] = {
    [OSAL_PRIO_IDLE]     = 1,
    [OSAL_PRIO_LOW]      = 2,
    [OSAL_PRIO_NORMAL]   = 5,
    [OSAL_PRIO_HIGH]     = 8,
    [OSAL_PRIO_REALTIME] = 12,
};

#define START_BIT BIT0

/*
 * The stack sizes in app_config.h were measured on a Cortex-M7. Xtensa code
 * needs more (register-window spill areas, larger call frames) and ESP-IDF's
 * C library formats with more stack: every task gets 1.5x + 1 KB. The
 * monitor task logs the head-room left, to tune the sizes from real figures.
 */
#define STACK_BYTES(requested) ((requested) + (requested) / 2u + 1024u)

static StaticEventGroup_t s_start_group_mem;
static EventGroupHandle_t s_start_group;
static portMUX_TYPE       s_critical_mux = portMUX_INITIALIZER_UNLOCKED;
#else
STATIC_ASSERT((int)OSAL_PRIO_REALTIME < configMAX_PRIORITIES, "one FreeRTOS priority per osal_prio_t");
#endif

static volatile bool s_started;

/* True when the caller is a running task that may block. */
static bool can_block(void)
{
#ifdef ESP_PLATFORM
    return s_started && xPortInIsrContext() == pdFALSE;
#else
    return s_started && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING;
#endif
}

static bool in_isr(void)
{
#ifdef ESP_PLATFORM
    return xPortInIsrContext() != pdFALSE;
#else
    return false; /* the POSIX port has no interrupts */
#endif
}

static TickType_t to_ticks(uint32_t timeout_ms)
{
    if (timeout_ms == OSAL_WAIT_FOREVER) {
        return portMAX_DELAY;
    }
    /* Round up, so that a short timeout never becomes 0 ticks. */
    return (TickType_t)(((uint64_t)timeout_ms * configTICK_RATE_HZ + 999u) / 1000u);
}

/* --- Kernel --------------------------------------------------------------- */

status_t osal_init(void)
{
#ifdef ESP_PLATFORM
    s_start_group = xEventGroupCreateStatic(&s_start_group_mem);
    return (s_start_group != NULL) ? STATUS_OK : STATUS_NO_MEMORY;
#else
    return STATUS_OK;
#endif
}

void osal_start(void)
{
    s_started = true;
#ifdef ESP_PLATFORM
    /* Release the tasks created so far; app_main() then returns. */
    (void)xEventGroupSetBits(s_start_group, START_BIT);
#else
    vTaskStartScheduler(); /* does not return */
#endif
}

/* --- Tasks ---------------------------------------------------------------- */

#ifdef ESP_PLATFORM
#define TASKS_MAX 16u

typedef struct {
    osal_task_fn_t fn;
    void          *arg;
} task_start_t;

static task_start_t s_task_start[TASKS_MAX];
static size_t       s_task_count;

/* Every task starts here and waits for osal_start(). */
static void task_trampoline(void *param)
{
    const task_start_t *start = param;

    (void)xEventGroupWaitBits(s_start_group, START_BIT, pdFALSE, pdTRUE, portMAX_DELAY);
    start->fn(start->arg);
    ASSERT(false); /* a task function must never return */
}
#endif

status_t osal_task_create(osal_task_t *task, const char *name, osal_task_fn_t fn, void *arg,
                          size_t stack_bytes, osal_prio_t prio)
{
    TaskHandle_t handle = NULL;

    if (fn == NULL || name == NULL || (int)prio < 0 || prio > OSAL_PRIO_REALTIME ||
        stack_bytes < (size_t)configMINIMAL_STACK_SIZE * sizeof(StackType_t)) {
        return STATUS_INVALID_ARG;
    }
#ifdef ESP_PLATFORM
    {
        task_start_t *start;

        if (s_start_group == NULL) {
            return STATUS_NOT_READY; /* osal_init() first */
        }
        osal_critical_enter();
        start = (s_task_count < TASKS_MAX) ? &s_task_start[s_task_count++] : NULL;
        osal_critical_exit();
        if (start == NULL) {
            return STATUS_NO_MEMORY;
        }
        start->fn  = fn;
        start->arg = arg;
        /* No core affinity: the SMP scheduler balances both cores. */
        if (xTaskCreatePinnedToCore(task_trampoline, name, (uint32_t)STACK_BYTES(stack_bytes),
                                    start, s_prio_map[prio], &handle,
                                    tskNO_AFFINITY) != pdPASS) {
            return STATUS_NO_MEMORY;
        }
    }
#else
    if (xTaskCreate(fn, name, (configSTACK_DEPTH_TYPE)(stack_bytes / sizeof(StackType_t)), arg,
                    (UBaseType_t)prio, &handle) != pdPASS) {
        return STATUS_NO_MEMORY;
    }
#endif
    if (task != NULL) {
        *task = (osal_task_t)handle;
    }
    return STATUS_OK;
}

void osal_delay_ms(uint32_t ms)
{
    if (can_block()) {
        vTaskDelay(to_ticks(ms));
    }
}

void osal_delay_until_ms(uint32_t *last_wake_ms, uint32_t period_ms)
{
    uint32_t now  = hal_time_ms();
    uint32_t next = *last_wake_ms + period_ms;
    int32_t  wait = (int32_t)(next - now);

    if (wait > 0) {
        osal_delay_ms((uint32_t)wait);
    } else {
        next = now; /* deadline missed: restart the period from here */
    }
    *last_wake_ms = next;
}

/* --- Mutex ---------------------------------------------------------------- */

status_t osal_mutex_create(osal_mutex_t *mutex)
{
    SemaphoreHandle_t handle;

    if (mutex == NULL) {
        return STATUS_INVALID_ARG;
    }
    handle = xSemaphoreCreateMutex();
    if (handle == NULL) {
        return STATUS_NO_MEMORY;
    }
    *mutex = (osal_mutex_t)handle;
    return STATUS_OK;
}

status_t osal_mutex_lock(osal_mutex_t mutex, uint32_t timeout_ms)
{
    if (mutex == NULL) {
        return STATUS_INVALID_ARG;
    }
    if (!can_block()) {
        return STATUS_NOT_READY;
    }
    return (xSemaphoreTake((SemaphoreHandle_t)mutex, to_ticks(timeout_ms)) == pdTRUE)
               ? STATUS_OK : STATUS_TIMEOUT;
}

status_t osal_mutex_unlock(osal_mutex_t mutex)
{
    if (mutex == NULL) {
        return STATUS_INVALID_ARG;
    }
    if (!can_block()) {
        return STATUS_NOT_READY;
    }
    return (xSemaphoreGive((SemaphoreHandle_t)mutex) == pdTRUE) ? STATUS_OK : STATUS_ERROR;
}

/* --- Semaphore ------------------------------------------------------------ */

status_t osal_sem_create(osal_sem_t *sem, uint32_t max_count, uint32_t initial_count)
{
    SemaphoreHandle_t handle;

    if (sem == NULL || max_count == 0u || initial_count > max_count) {
        return STATUS_INVALID_ARG;
    }
    handle = xSemaphoreCreateCounting(max_count, initial_count);
    if (handle == NULL) {
        return STATUS_NO_MEMORY;
    }
    *sem = (osal_sem_t)handle;
    return STATUS_OK;
}

status_t osal_sem_take(osal_sem_t sem, uint32_t timeout_ms)
{
    if (sem == NULL) {
        return STATUS_INVALID_ARG;
    }
    if (!can_block()) {
        return STATUS_NOT_READY;
    }
    return (xSemaphoreTake((SemaphoreHandle_t)sem, to_ticks(timeout_ms)) == pdTRUE)
               ? STATUS_OK : STATUS_TIMEOUT;
}

status_t osal_sem_give(osal_sem_t sem)
{
    if (sem == NULL) {
        return STATUS_INVALID_ARG;
    }
    if (in_isr()) {
        return osal_sem_give_from_isr(sem);
    }
    return (xSemaphoreGive((SemaphoreHandle_t)sem) == pdTRUE) ? STATUS_OK : STATUS_BUSY;
}

status_t osal_sem_give_from_isr(osal_sem_t sem)
{
    BaseType_t woken = pdFALSE;
    BaseType_t given;

    if (sem == NULL) {
        return STATUS_INVALID_ARG;
    }
    given = xSemaphoreGiveFromISR((SemaphoreHandle_t)sem, &woken);
    portYIELD_FROM_ISR(woken);
    return (given == pdTRUE) ? STATUS_OK : STATUS_BUSY; /* busy = already at max count */
}

/* --- Queue ---------------------------------------------------------------- */

status_t osal_queue_create(osal_queue_t *queue, size_t item_size, size_t length)
{
    QueueHandle_t handle;

    if (queue == NULL || item_size == 0u || length == 0u) {
        return STATUS_INVALID_ARG;
    }
    handle = xQueueCreate((UBaseType_t)length, (UBaseType_t)item_size);
    if (handle == NULL) {
        return STATUS_NO_MEMORY;
    }
    *queue = (osal_queue_t)handle;
    return STATUS_OK;
}

status_t osal_queue_send(osal_queue_t queue, const void *item, uint32_t timeout_ms)
{
    if (queue == NULL || item == NULL) {
        return STATUS_INVALID_ARG;
    }
    if (!can_block()) {
        return STATUS_NOT_READY;
    }
    return (xQueueSend((QueueHandle_t)queue, item, to_ticks(timeout_ms)) == pdTRUE)
               ? STATUS_OK : STATUS_TIMEOUT;
}

status_t osal_queue_send_from_isr(osal_queue_t queue, const void *item)
{
    BaseType_t woken = pdFALSE;
    BaseType_t sent;

    if (queue == NULL || item == NULL) {
        return STATUS_INVALID_ARG;
    }
    sent = xQueueSendFromISR((QueueHandle_t)queue, item, &woken);
    portYIELD_FROM_ISR(woken);
    return (sent == pdTRUE) ? STATUS_OK : STATUS_BUSY; /* busy = queue full, item dropped */
}

status_t osal_queue_receive(osal_queue_t queue, void *item, uint32_t timeout_ms)
{
    if (queue == NULL || item == NULL) {
        return STATUS_INVALID_ARG;
    }
    if (!can_block()) {
        return STATUS_NOT_READY;
    }
    return (xQueueReceive((QueueHandle_t)queue, item, to_ticks(timeout_ms)) == pdTRUE)
               ? STATUS_OK : STATUS_TIMEOUT;
}

/* --- Critical section ----------------------------------------------------- */

void osal_critical_enter(void)
{
#ifdef ESP_PLATFORM
    taskENTER_CRITICAL(&s_critical_mux); /* spinlock: excludes the other core too */
#else
    taskENTER_CRITICAL();
#endif
}

void osal_critical_exit(void)
{
#ifdef ESP_PLATFORM
    taskEXIT_CRITICAL(&s_critical_mux);
#else
    taskEXIT_CRITICAL();
#endif
}

/* --- Diagnostics ---------------------------------------------------------- */

size_t osal_task_list(osal_task_info_t *list, size_t max)
{
#if configUSE_TRACE_FACILITY
    static TaskStatus_t status[TASK_LIST_MAX]; /* static: too big for the caller's stack */
    UBaseType_t         count;

    if (list == NULL || max == 0u) {
        return 0;
    }
    /* Returns 0 when there are more tasks than room in status[]. */
    count = uxTaskGetSystemState(status, TASK_LIST_MAX, NULL);
    if (count > max) {
        count = (UBaseType_t)max;
    }
    for (UBaseType_t i = 0; i < count; i++) {
        list[i].name = status[i].pcTaskName;
#if defined(OSAL_PORT_STACK_UNMEASURED) && OSAL_PORT_STACK_UNMEASURED
        list[i].stack_free_min_bytes = 0; /* host threads have their own stacks */
#else
        list[i].stack_free_min_bytes = (size_t)status[i].usStackHighWaterMark * sizeof(StackType_t);
#endif
    }
    return (size_t)count;
#else
    (void)list;
    (void)max;
    return 0;
#endif
}

void osal_mem_info(osal_mem_info_t *info)
{
    if (info == NULL) {
        return;
    }
#ifdef ESP_PLATFORM
    /* RTOS objects and stacks come from internal RAM. */
    info->heap_bytes      = heap_caps_get_total_size(MALLOC_CAP_INTERNAL);
    info->heap_free_bytes = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
#else
    info->heap_bytes      = configTOTAL_HEAP_SIZE;
    info->heap_free_bytes = xPortGetFreeHeapSize();
#endif
}

uint32_t osal_idle_time_us(void)
{
#if configGENERATE_RUN_TIME_STATS
#ifdef ESP_PLATFORM
    /* Average of both cores' idle time, so that the load reads 0..100 %. */
    uint64_t idle = 0;

    for (BaseType_t core = 0; core < configNUMBER_OF_CORES; core++) {
        idle += ulTaskGetIdleRunTimeCounterForCore(core);
    }
    return (uint32_t)(idle / configNUMBER_OF_CORES);
#else
    return (uint32_t)ulTaskGetIdleRunTimeCounter();
#endif
#else
    return 0;
#endif
}
