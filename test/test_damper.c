#include "lib/damper.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_first_update_jumps(void)
{
    damper_t d;

    damper_init(&d, 200);
    TEST_ASSERT_EQUAL_FLOAT(80.0f, damper_update(&d, 80.0f, 16));
}

static void test_step_response_and_rate_independence(void)
{
    damper_t fast;
    damper_t slow;

    damper_init(&fast, 200);
    damper_init(&slow, 200);
    damper_reset(&fast, 0.0f);
    damper_reset(&slow, 0.0f);

    /* 600 ms (three time constants) at 60 fps and at 20 fps. */
    for (int i = 0; i < 36; i++) {
        (void)damper_update(&fast, 100.0f, 1000 / 60);
    }
    for (int i = 0; i < 12; i++) {
        (void)damper_update(&slow, 100.0f, 50);
    }
    TEST_ASSERT_FLOAT_WITHIN(5.0f, 95.0f, fast.value);
    TEST_ASSERT_FLOAT_WITHIN(5.0f, 95.0f, slow.value);
    TEST_ASSERT_TRUE(fast.value < 100.0f && slow.value < 100.0f); /* never overshoots */
}

static void test_zero_tau_follows_directly(void)
{
    damper_t d;

    damper_init(&d, 0);
    (void)damper_update(&d, 10.0f, 16);
    TEST_ASSERT_EQUAL_FLOAT(-3.0f, damper_update(&d, -3.0f, 16));
}

static void test_large_step_time_lands_close(void)
{
    damper_t d;

    damper_init(&d, 100);
    damper_reset(&d, 0.0f);
    TEST_ASSERT_TRUE(damper_update(&d, 50.0f, 10000) > 49.0f); /* a long stall does not overshoot */
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_first_update_jumps);
    RUN_TEST(test_step_response_and_rate_independence);
    RUN_TEST(test_zero_tau_follows_directly);
    RUN_TEST(test_large_step_time_lands_close);
    return UNITY_END();
}
