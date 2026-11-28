/*
 * Port functions needed by modules under test, without a port:
 *   hal_time  a clock the test moves by hand (test_clock_advance_ms)
 *   osal      single-threaded: critical sections do nothing, a delay
 *             moves the clock
 *   board     board_fatal() ends the test run with a failure
 */
#include <stdio.h>
#include <stdlib.h>

#include "port/board.h"
#include "port/hal_time.h"
#include "port/osal.h"
#include "support/stubs.h"

static uint32_t s_now_ms;

void test_clock_advance_ms(uint32_t ms)
{
    s_now_ms += ms;
}

uint32_t hal_time_ms(void)
{
    return s_now_ms;
}

uint64_t hal_time_us(void)
{
    return (uint64_t)s_now_ms * 1000u;
}

void hal_delay_ms(uint32_t ms)
{
    s_now_ms += ms;
}

void hal_delay_us(uint32_t us)
{
    (void)us;
}

void osal_delay_ms(uint32_t ms)
{
    s_now_ms += ms;
}

void osal_critical_enter(void)
{
}

void osal_critical_exit(void)
{
}

_Noreturn void board_fatal(void)
{
    fprintf(stderr, "board_fatal() called (failed ASSERT in the code under test?)\n");
    exit(EXIT_FAILURE);
}
