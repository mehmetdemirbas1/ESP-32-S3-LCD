#include <string.h>

#include "lib/vehicle_data.h"
#include "support/stubs.h"
#include "unity.h"

void setUp(void)
{
    vehicle_data_init();
}

void tearDown(void) {}

static void test_never_received(void)
{
    float v = 7.0f;

    TEST_ASSERT_EQUAL(STATUS_NOT_READY, vehicle_data_get(VEHICLE_SPEED, &v));
    TEST_ASSERT_EQUAL_FLOAT(7.0f, v);
    TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, vehicle_data_age_ms(VEHICLE_SPEED));
}

static void test_fresh_then_stale(void)
{
    float v = 0.0f;

    vehicle_data_set(VEHICLE_ENGINE_RPM, 2500.0f, 300);
    TEST_ASSERT_EQUAL(STATUS_OK, vehicle_data_get(VEHICLE_ENGINE_RPM, &v));
    TEST_ASSERT_EQUAL_FLOAT(2500.0f, v);

    test_clock_advance_ms(300);
    TEST_ASSERT_EQUAL(STATUS_OK, vehicle_data_get(VEHICLE_ENGINE_RPM, &v));
    TEST_ASSERT_EQUAL_UINT32(300, vehicle_data_age_ms(VEHICLE_ENGINE_RPM));

    test_clock_advance_ms(1);
    v = 0.0f;
    TEST_ASSERT_EQUAL(STATUS_TIMEOUT, vehicle_data_get(VEHICLE_ENGINE_RPM, &v));
    TEST_ASSERT_EQUAL_FLOAT(2500.0f, v); /* last value still given */

    vehicle_data_set(VEHICLE_ENGINE_RPM, 900.0f, 300);
    TEST_ASSERT_EQUAL(STATUS_OK, vehicle_data_get(VEHICLE_ENGINE_RPM, &v));
}

static void test_zero_timeout_never_stale(void)
{
    float v;

    vehicle_data_set(VEHICLE_ODOMETER, 12345.6f, 0);
    test_clock_advance_ms(1000000);
    TEST_ASSERT_EQUAL(STATUS_OK, vehicle_data_get(VEHICLE_ODOMETER, &v));
}

static void test_invalidate(void)
{
    float v;

    vehicle_data_set(VEHICLE_FUEL_LEVEL, 40.0f, 1000);
    vehicle_data_invalidate(VEHICLE_FUEL_LEVEL);
    TEST_ASSERT_EQUAL(STATUS_NOT_READY, vehicle_data_get(VEHICLE_FUEL_LEVEL, &v));
}

static void test_bad_arguments_and_names(void)
{
    float v;

    TEST_ASSERT_EQUAL(STATUS_INVALID_ARG, vehicle_data_get(VEHICLE_SIGNAL_COUNT, &v));
    TEST_ASSERT_EQUAL(STATUS_INVALID_ARG, vehicle_data_get(VEHICLE_SPEED, NULL));
    vehicle_data_set(VEHICLE_SIGNAL_COUNT, 1.0f, 0); /* ignored, must not crash */
    TEST_ASSERT_EQUAL_STRING("?", vehicle_signal_name(VEHICLE_SIGNAL_COUNT));

    for (int s = 0; s < (int)VEHICLE_SIGNAL_COUNT; s++) {
        const char *name = vehicle_signal_name((vehicle_signal_t)s);

        TEST_ASSERT_NOT_NULL(name);
        TEST_ASSERT_TRUE(strlen(name) > 1u); /* every catalogue entry has a name */
        TEST_ASSERT_NOT_NULL(vehicle_signal_unit((vehicle_signal_t)s));
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_never_received);
    RUN_TEST(test_fresh_then_stale);
    RUN_TEST(test_zero_timeout_never_stale);
    RUN_TEST(test_invalidate);
    RUN_TEST(test_bad_arguments_and_names);
    return UNITY_END();
}
