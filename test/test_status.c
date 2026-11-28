#include <string.h>

#include "port/status.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_every_code_has_its_own_name(void)
{
    static const status_t codes[] = {
        STATUS_OK, STATUS_ERROR, STATUS_INVALID_ARG, STATUS_TIMEOUT,
        STATUS_BUSY, STATUS_NOT_READY, STATUS_NOT_SUPPORTED, STATUS_NO_MEMORY,
    };
    const size_t count = sizeof(codes) / sizeof(codes[0]);

    for (size_t i = 0; i < count; i++) {
        const char *name = status_str(codes[i]);

        TEST_ASSERT_NOT_NULL(name);
        TEST_ASSERT_TRUE(strlen(name) > 1u); /* "?" is the unknown-code answer */
        for (size_t j = 0; j < i; j++) {
            TEST_ASSERT_TRUE(strcmp(name, status_str(codes[j])) != 0);
        }
    }
}

static void test_ok_is_zero(void)
{
    /* Code relies on "if (st)" style checks never being needed, but 0 must stay OK. */
    TEST_ASSERT_EQUAL_INT(0, STATUS_OK);
    TEST_ASSERT_EQUAL_STRING("OK", status_str(STATUS_OK));
}

static void test_unknown_code_is_safe(void)
{
    TEST_ASSERT_EQUAL_STRING("?", status_str((status_t)1000));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_every_code_has_its_own_name);
    RUN_TEST(test_ok_is_zero);
    RUN_TEST(test_unknown_code_is_safe);
    return UNITY_END();
}
