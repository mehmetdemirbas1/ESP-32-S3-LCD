#include "port/can_timing.h"
#include "unity.h"

/* bxCAN (STM32F7) register limits, as used by the Nucleo port. */
static const can_timing_limits_t s_bxcan = {
    .prescaler_max = 1024u,
    .tseg1_min = 1u, .tseg1_max = 16u,
    .tseg2_min = 1u, .tseg2_max = 8u,
    .sjw_max = 4u,
};

#define APB1_HZ 54000000u

void setUp(void) {}
void tearDown(void) {}

static void check_exact(uint32_t bitrate)
{
    can_timing_t t;
    uint32_t     tq;

    TEST_ASSERT_EQUAL(STATUS_OK, can_timing_calc(APB1_HZ, bitrate, 875u, &s_bxcan, &t));
    tq = 1u + t.tseg1 + t.tseg2;
    TEST_ASSERT_EQUAL_UINT32(bitrate, t.bitrate);
    TEST_ASSERT_EQUAL_UINT32(APB1_HZ, (uint32_t)t.prescaler * tq * bitrate);
    TEST_ASSERT_UINT16_WITHIN(25u, 875u, t.sample_point_permille);
    TEST_ASSERT_TRUE(t.tseg1 >= 1u && t.tseg1 <= 16u);
    TEST_ASSERT_TRUE(t.tseg2 >= 1u && t.tseg2 <= 8u);
    TEST_ASSERT_TRUE(t.sjw >= 1u && t.sjw <= 4u && t.sjw <= t.tseg2);
}

static void test_common_bitrates_are_exact_at_54_mhz(void)
{
    check_exact(50000u);   /* Fiat B-CAN class bus */
    check_exact(125000u);
    check_exact(250000u);
    check_exact(500000u);  /* powertrain C-CAN class bus */
    check_exact(1000000u);
}

static void test_500k_at_54_mhz_uses_18_tq(void)
{
    can_timing_t t;

    TEST_ASSERT_EQUAL(STATUS_OK, can_timing_calc(APB1_HZ, 500000u, 875u, &s_bxcan, &t));
    /* 54 MHz / 500 kbit/s = 108 = 6 * 18; 18 tq gives 88.9 % (16/18), the closest to 87.5 %. */
    TEST_ASSERT_EQUAL_UINT16(6u, t.prescaler);
    TEST_ASSERT_EQUAL_UINT8(15u, t.tseg1);
    TEST_ASSERT_EQUAL_UINT8(2u, t.tseg2);
    TEST_ASSERT_EQUAL_UINT8(2u, t.sjw);
    TEST_ASSERT_EQUAL_UINT16(888u, t.sample_point_permille);
}

static void test_prefers_more_tq_near_the_sample_point(void)
{
    can_timing_t t;

    /* 8 tq would hit 87.5 % exactly but leaves SJW = 1; 18 tq (88.9 %) is preferred. */
    TEST_ASSERT_EQUAL(STATUS_OK, can_timing_calc(APB1_HZ, 50000u, 875u, &s_bxcan, &t));
    TEST_ASSERT_EQUAL_UINT8(18u, 1u + t.tseg1 + t.tseg2);
    TEST_ASSERT_EQUAL_UINT16(60u, t.prescaler);
    TEST_ASSERT_EQUAL(STATUS_OK, can_timing_calc(APB1_HZ, 250000u, 875u, &s_bxcan, &t));
    TEST_ASSERT_EQUAL_UINT8(18u, 1u + t.tseg1 + t.tseg2);
    TEST_ASSERT_TRUE(t.sjw >= 2u);
}

static void test_requested_sample_point_is_followed(void)
{
    can_timing_t t;

    TEST_ASSERT_EQUAL(STATUS_OK, can_timing_calc(APB1_HZ, 125000u, 750u, &s_bxcan, &t));
    TEST_ASSERT_UINT16_WITHIN(20u, 750u, t.sample_point_permille);
}

static void test_impossible_bitrate_is_rejected(void)
{
    can_timing_t t;

    /* Needs fewer than 3 tq per bit. */
    TEST_ASSERT_EQUAL(STATUS_INVALID_ARG, can_timing_calc(APB1_HZ, 20000000u, 875u, &s_bxcan, &t));
    /* Would need a prescaler above 1024 even with 25 tq. */
    TEST_ASSERT_EQUAL(STATUS_INVALID_ARG, can_timing_calc(APB1_HZ, 1000u, 875u, &s_bxcan, &t));
}

static void test_inexact_clock_within_tolerance(void)
{
    can_timing_t t;

    /* 16 MHz cannot make 83.333 kbit/s exactly; 0.5 % is accepted. */
    TEST_ASSERT_EQUAL(STATUS_OK, can_timing_calc(16000000u, 83333u, 875u, &s_bxcan, &t));
    TEST_ASSERT_UINT32_WITHIN(83333u / 200u, 83333u, t.bitrate);
}

static void test_bad_arguments(void)
{
    can_timing_t        t;
    can_timing_limits_t no_sjw = s_bxcan;

    no_sjw.sjw_max = 0u;
    TEST_ASSERT_EQUAL(STATUS_INVALID_ARG, can_timing_calc(APB1_HZ, 500000u, 875u, NULL, &t));
    TEST_ASSERT_EQUAL(STATUS_INVALID_ARG, can_timing_calc(APB1_HZ, 500000u, 875u, &s_bxcan, NULL));
    TEST_ASSERT_EQUAL(STATUS_INVALID_ARG, can_timing_calc(0u, 500000u, 875u, &s_bxcan, &t));
    TEST_ASSERT_EQUAL(STATUS_INVALID_ARG, can_timing_calc(APB1_HZ, 0u, 875u, &s_bxcan, &t));
    TEST_ASSERT_EQUAL(STATUS_INVALID_ARG, can_timing_calc(APB1_HZ, 500000u, 1000u, &s_bxcan, &t));
    TEST_ASSERT_EQUAL(STATUS_INVALID_ARG, can_timing_calc(APB1_HZ, 500000u, 875u, &no_sjw, &t));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_common_bitrates_are_exact_at_54_mhz);
    RUN_TEST(test_500k_at_54_mhz_uses_18_tq);
    RUN_TEST(test_prefers_more_tq_near_the_sample_point);
    RUN_TEST(test_requested_sample_point_is_followed);
    RUN_TEST(test_impossible_bitrate_is_rejected);
    RUN_TEST(test_inexact_clock_within_tolerance);
    RUN_TEST(test_bad_arguments);
    return UNITY_END();
}
