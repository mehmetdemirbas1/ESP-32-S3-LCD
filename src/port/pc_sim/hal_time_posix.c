/* hal_time on the host's monotonic clock, counted from program start. */
#include "port/hal_time.h"

#include <time.h>

#include "port/osal.h"

static uint64_t now_ns(void)
{
    struct timespec t;

    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec;
}

static uint64_t start_ns(void)
{
    static uint64_t s_start; /* first call happens in board_init(), single-threaded */

    if (s_start == 0u) {
        s_start = now_ns();
    }
    return s_start;
}

uint64_t hal_time_us(void)
{
    uint64_t start = start_ns();

    return (now_ns() - start) / 1000u;
}

uint32_t hal_time_ms(void)
{
    return (uint32_t)(hal_time_us() / 1000u);
}

void hal_delay_ms(uint32_t ms)
{
    uint32_t start = hal_time_ms();

    osal_delay_ms(ms); /* sleeps when called from a running task */
    while ((hal_time_ms() - start) < ms) {
        /* before the scheduler runs: busy-wait */
    }
}

void hal_delay_us(uint32_t us)
{
    uint64_t end = hal_time_us() + us;

    while (hal_time_us() < end) {
    }
}
