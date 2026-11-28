/* Software CAN devices: replay timing and the generator's drive cycle. */
#include <string.h>

#include "port/hal_time.h"
#include "lib/can_decode.h"
#include "lib/can_source.h"
#include "support/stubs.h"
#include "unity.h"

static const can_config_t s_cfg = { 500000u, CAN_MODE_LISTEN_ONLY };

void setUp(void)
{
    vehicle_data_init();
}

void tearDown(void) {}

/* --- Replay --------------------------------------------------------------------- */

static const can_frame_t s_log[] = {
    { .timestamp_us = 1000000, .id = 0x100, .dlc = 1, .data = { 1 } },
    { .timestamp_us = 1000000, .id = 0x101, .dlc = 1, .data = { 2 } },
    { .timestamp_us = 1050000, .id = 0x102, .dlc = 1, .data = { 3 } },
};

static void test_replay_keeps_relative_timing(void)
{
    can_replay_t replay;
    hal_can_t    dev;
    can_frame_t  f;
    uint64_t     t0;

    can_replay_create(&replay, s_log, 3, false, &dev);
    TEST_ASSERT_EQUAL(STATUS_OK, hal_can_init(&dev, &s_cfg));
    TEST_ASSERT_EQUAL(STATUS_NOT_READY, hal_can_receive(&dev, &f, 0));
    TEST_ASSERT_EQUAL(STATUS_OK, hal_can_start(&dev));
    t0 = hal_time_us();

    TEST_ASSERT_EQUAL(STATUS_OK, hal_can_receive(&dev, &f, 100));
    TEST_ASSERT_EQUAL_HEX32(0x100, f.id);
    TEST_ASSERT_EQUAL_UINT64(t0, f.timestamp_us);
    TEST_ASSERT_EQUAL(STATUS_OK, hal_can_receive(&dev, &f, 100));
    TEST_ASSERT_EQUAL_HEX32(0x101, f.id);

    /* The third frame is 50 ms later: a 10 ms wait times out, a longer one gets it. */
    TEST_ASSERT_EQUAL(STATUS_TIMEOUT, hal_can_receive(&dev, &f, 10));
    TEST_ASSERT_EQUAL(STATUS_OK, hal_can_receive(&dev, &f, 100));
    TEST_ASSERT_EQUAL_HEX32(0x102, f.id);
    TEST_ASSERT_EQUAL_UINT64(t0 + 50000u, f.timestamp_us);
    TEST_ASSERT_TRUE(hal_time_us() >= t0 + 50000u);

    /* No loop: nothing more. */
    TEST_ASSERT_EQUAL(STATUS_TIMEOUT, hal_can_receive(&dev, &f, 100));
}

static void test_replay_loops(void)
{
    can_replay_t replay;
    hal_can_t    dev;
    can_frame_t  f;
    can_status_t st;

    can_replay_create(&replay, s_log, 3, true, &dev);
    (void)hal_can_init(&dev, &s_cfg);
    (void)hal_can_start(&dev);
    for (int i = 0; i < 7; i++) {
        TEST_ASSERT_EQUAL(STATUS_OK, hal_can_receive(&dev, &f, 1000));
    }
    TEST_ASSERT_EQUAL_HEX32(0x100, f.id); /* 7th = first frame of the third pass */
    TEST_ASSERT_EQUAL(STATUS_OK, hal_can_get_status(&dev, &st));
    TEST_ASSERT_EQUAL_UINT32(7, st.rx_frames);
    TEST_ASSERT_EQUAL(STATUS_NOT_SUPPORTED, hal_can_transmit(&dev, &f, 0));
    TEST_ASSERT_EQUAL(STATUS_NOT_SUPPORTED, hal_can_set_filter(&dev, 0, 0, 0, false));
}

/* --- Generator ------------------------------------------------------------------ */

static const can_signal_def_t s_signals[] = {
    { .signal = VEHICLE_SPEED, .id = 0x200, .start_bit = 0, .length = 16,
      .byte_order = CAN_BYTE_ORDER_INTEL, .scale = 0.01f, .timeout_ms = 300 },
    { .signal = VEHICLE_ENGINE_RPM, .id = 0x200, .start_bit = 23, .length = 16,
      .byte_order = CAN_BYTE_ORDER_MOTOROLA, .scale = 0.25f, .timeout_ms = 300 },
    { .signal = VEHICLE_TURN_LEFT, .id = 0x300, .start_bit = 0, .length = 1,
      .byte_order = CAN_BYTE_ORDER_INTEL, .scale = 1.0f, .timeout_ms = 300 },
    { .signal = VEHICLE_COOLANT_TEMP, .id = 0x18FF0001, .extended = true, .start_bit = 0,
      .length = 8, .byte_order = CAN_BYTE_ORDER_INTEL, .scale = 1.0f, .offset = -40.0f,
      .timeout_ms = 1000 },
};
static const vehicle_def_t s_vehicle = { "sim test", 500000u, s_signals,
                                         sizeof(s_signals) / sizeof(s_signals[0]) };

static void test_profile_is_plausible(void)
{
    TEST_ASSERT_EQUAL_FLOAT(0.0f, can_sim_profile(VEHICLE_SPEED, 0));
    TEST_ASSERT_EQUAL_FLOAT(120.0f, can_sim_profile(VEHICLE_SPEED, 25000));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, can_sim_profile(VEHICLE_GEAR, 50000));
    TEST_ASSERT_EQUAL_FLOAT(6.0f, can_sim_profile(VEHICLE_GEAR, 25000));
    for (uint32_t t = 0; t < CAN_SIM_CYCLE_MS; t += 250u) {
        float rpm = can_sim_profile(VEHICLE_ENGINE_RPM, t);

        TEST_ASSERT_TRUE(rpm >= 800.0f && rpm <= 6500.0f);
    }
    TEST_ASSERT_EQUAL_FLOAT(1.0f, can_sim_profile(VEHICLE_TURN_LEFT, 22000));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, can_sim_profile(VEHICLE_TURN_LEFT, 22400));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, can_sim_profile(VEHICLE_TURN_RIGHT, 22000));
}

static void test_generator_frames_decode_to_profile(void)
{
    can_sim_t   sim;
    hal_can_t   dev;
    can_frame_t f;
    float       v;
    uint64_t    t0;

    can_sim_create(&sim, &s_vehicle, 100, &dev);
    TEST_ASSERT_EQUAL(STATUS_OK, hal_can_init(&dev, &s_cfg));
    TEST_ASSERT_EQUAL(STATUS_OK, hal_can_start(&dev));
    t0 = hal_time_us();

    /* One period = three frames (0x200, 0x300, 0x18FF0001), all due at once. */
    for (int i = 0; i < 3; i++) {
        TEST_ASSERT_EQUAL(STATUS_OK, hal_can_receive(&dev, &f, 1000));
        TEST_ASSERT_EQUAL_UINT64(t0, f.timestamp_us);
        (void)can_decode_frame(&s_vehicle, &f);
    }
    TEST_ASSERT_TRUE(f.extended);
    TEST_ASSERT_EQUAL(STATUS_OK, vehicle_data_get(VEHICLE_SPEED, &v));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, v);
    TEST_ASSERT_EQUAL(STATUS_OK, vehicle_data_get(VEHICLE_ENGINE_RPM, &v));
    TEST_ASSERT_FLOAT_WITHIN(0.25f, 850.0f, v);
    TEST_ASSERT_EQUAL(STATUS_OK, vehicle_data_get(VEHICLE_COOLANT_TEMP, &v));
    TEST_ASSERT_FLOAT_WITHIN(0.5f, 20.0f, v);

    /* The next period starts 100 ms later: receive() waits for it. */
    TEST_ASSERT_EQUAL(STATUS_OK, hal_can_receive(&dev, &f, 1000));
    TEST_ASSERT_EQUAL_HEX32(0x200, f.id);
    TEST_ASSERT_EQUAL_UINT64(t0 + 100000u, f.timestamp_us);
    TEST_ASSERT_TRUE(hal_time_us() >= t0 + 100000u);
    (void)hal_can_receive(&dev, &f, 1000);
    (void)hal_can_receive(&dev, &f, 1000);

    /* A consumer that falls 10 s behind gets current values, not a burst of old periods. */
    test_clock_advance_ms(10000);
    TEST_ASSERT_EQUAL(STATUS_OK, hal_can_receive(&dev, &f, 1000));
    TEST_ASSERT_EQUAL_UINT64(hal_time_us(), f.timestamp_us);
    (void)can_decode_frame(&s_vehicle, &f);
    TEST_ASSERT_EQUAL(STATUS_OK, vehicle_data_get(VEHICLE_SPEED, &v));
    TEST_ASSERT_FLOAT_WITHIN(0.5f, can_sim_profile(VEHICLE_SPEED, (uint32_t)((f.timestamp_us - t0) / 1000u)), v);
    TEST_ASSERT_TRUE(v > 50.0f);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_replay_keeps_relative_timing);
    RUN_TEST(test_replay_loops);
    RUN_TEST(test_profile_is_plausible);
    RUN_TEST(test_generator_frames_decode_to_profile);
    return UNITY_END();
}
