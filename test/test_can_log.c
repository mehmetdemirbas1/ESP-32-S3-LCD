#include <string.h>

#include "lib/can_log.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_standard_frame(void)
{
    can_frame_t f = { .timestamp_us = UINT64_C(12500042), .id = 0x123, .dlc = 4,
                      .data = { 0xDE, 0xAD, 0xBE, 0xEF } };
    char        line[CAN_LOG_LINE_MAX];
    size_t      len = can_log_format(&f, "can0", line, sizeof(line));

    TEST_ASSERT_EQUAL_STRING("(0000000012.500042) can0 123#DEADBEEF\n", line);
    TEST_ASSERT_EQUAL_size_t(strlen(line), len);
}

static void test_extended_empty_and_remote(void)
{
    can_frame_t f = { .timestamp_us = 0, .id = 0x18FEF100, .extended = true, .dlc = 0 };
    char        line[CAN_LOG_LINE_MAX];

    TEST_ASSERT_TRUE(can_log_format(&f, "can1", line, sizeof(line)) > 0u);
    TEST_ASSERT_EQUAL_STRING("(0000000000.000000) can1 18FEF100#\n", line);

    f.id = 0x7FF;
    f.extended = false;
    f.rtr = true;
    f.dlc = 2;
    TEST_ASSERT_TRUE(can_log_format(&f, "can0", line, sizeof(line)) > 0u);
    TEST_ASSERT_EQUAL_STRING("(0000000000.000000) can0 7FF#R\n", line);
}

static void test_longest_line_fits(void)
{
    can_frame_t f = { .timestamp_us = UINT64_MAX, .id = 0x1FFFFFFF, .extended = true, .dlc = 8,
                      .data = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF } };
    char        line[CAN_LOG_LINE_MAX];
    size_t      len = can_log_format(&f, "abcdefgh", line, sizeof(line));

    TEST_ASSERT_TRUE(len > 0u && len < CAN_LOG_LINE_MAX);
    TEST_ASSERT_EQUAL_CHAR('\n', line[len - 1u]);
}

static void test_rejects_bad_input(void)
{
    can_frame_t f = { .id = 0x100, .dlc = 9 };
    char        line[CAN_LOG_LINE_MAX];

    TEST_ASSERT_EQUAL_size_t(0, can_log_format(&f, "can0", line, sizeof(line)));
    f.dlc = 1;
    TEST_ASSERT_EQUAL_size_t(0, can_log_format(&f, "", line, sizeof(line)));
    TEST_ASSERT_EQUAL_size_t(0, can_log_format(&f, "can0", line, 10));
    TEST_ASSERT_EQUAL_size_t(0, can_log_format(NULL, "can0", line, sizeof(line)));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_standard_frame);
    RUN_TEST(test_extended_empty_and_remote);
    RUN_TEST(test_longest_line_fits);
    RUN_TEST(test_rejects_bad_input);
    return UNITY_END();
}
