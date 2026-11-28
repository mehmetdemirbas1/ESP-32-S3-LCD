/* Test doubles for port functions (stubs.c). */
#ifndef TESTS_SUPPORT_STUBS_H
#define TESTS_SUPPORT_STUBS_H

#include <stdint.h>

/* Moves the fake hal_time clock forward. */
void test_clock_advance_ms(uint32_t ms);

#endif /* TESTS_SUPPORT_STUBS_H */
