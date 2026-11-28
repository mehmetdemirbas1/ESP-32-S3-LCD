#include <string.h>

#include "lib/can_decode.h"
#include "lib/vehicle_data.h"
#include "support/stubs.h"
#include "unity.h"

void setUp(void)
{
    vehicle_data_init();
}

void tearDown(void) {}

static can_frame_t frame_of(uint32_t id, uint8_t dlc, const uint8_t *data)
{
    can_frame_t f;

    memset(&f, 0, sizeof(f));
    f.id = id;
    f.dlc = dlc;
    if (data != NULL) {
        memcpy(f.data, data, dlc);
    }
    return f;
}

static can_signal_def_t sig(uint8_t start, uint8_t length, can_byte_order_t order)
{
    can_signal_def_t d;

    memset(&d, 0, sizeof(d));
    d.signal = VEHICLE_SPEED;
    d.id = 0x123;
    d.start_bit = start;
    d.length = length;
    d.byte_order = order;
    d.scale = 1.0f;
    return d;
}

static void test_intel_raw(void)
{
    static const uint8_t data[8] = { 0x34, 0x12, 0xAB, 0xCD };
    can_frame_t          f = frame_of(0x123, 4, data);
    can_signal_def_t     d = sig(0, 16, CAN_BYTE_ORDER_INTEL);
    uint64_t             raw;

    TEST_ASSERT_EQUAL(STATUS_OK, can_signal_raw(&d, &f, &raw));
    TEST_ASSERT_EQUAL_HEX64(0x1234, raw);

    d = sig(20, 8, CAN_BYTE_ORDER_INTEL); /* high nibble of byte 2, low nibble of byte 3 */
    TEST_ASSERT_EQUAL(STATUS_OK, can_signal_raw(&d, &f, &raw));
    TEST_ASSERT_EQUAL_HEX64(0xDA, raw);

    d = sig(9, 1, CAN_BYTE_ORDER_INTEL); /* byte 1 = 0x12: bit 1 set */
    TEST_ASSERT_EQUAL(STATUS_OK, can_signal_raw(&d, &f, &raw));
    TEST_ASSERT_EQUAL_HEX64(1, raw);
}

static void test_motorola_raw(void)
{
    static const uint8_t data[8] = { 0x0A, 0xBC, 0x12, 0x34 };
    can_frame_t          f = frame_of(0x123, 4, data);
    can_signal_def_t     d = sig(7, 16, CAN_BYTE_ORDER_MOTOROLA); /* bytes 0..1, big endian */
    uint64_t             raw;

    TEST_ASSERT_EQUAL(STATUS_OK, can_signal_raw(&d, &f, &raw));
    TEST_ASSERT_EQUAL_HEX64(0x0ABC, raw);

    d = sig(3, 12, CAN_BYTE_ORDER_MOTOROLA); /* low nibble of byte 0 + byte 1 */
    TEST_ASSERT_EQUAL(STATUS_OK, can_signal_raw(&d, &f, &raw));
    TEST_ASSERT_EQUAL_HEX64(0xABC, raw);

    d = sig(23, 16, CAN_BYTE_ORDER_MOTOROLA); /* bytes 2..3 */
    TEST_ASSERT_EQUAL(STATUS_OK, can_signal_raw(&d, &f, &raw));
    TEST_ASSERT_EQUAL_HEX64(0x1234, raw);
}

static void test_full_64_bits(void)
{
    static const uint8_t data[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    can_frame_t          f = frame_of(0x123, 8, data);
    can_signal_def_t     d = sig(0, 64, CAN_BYTE_ORDER_INTEL);
    uint64_t             raw;

    TEST_ASSERT_EQUAL(STATUS_OK, can_signal_raw(&d, &f, &raw));
    TEST_ASSERT_EQUAL_HEX64(UINT64_C(0x0807060504030201), raw);
    d = sig(7, 64, CAN_BYTE_ORDER_MOTOROLA);
    TEST_ASSERT_EQUAL(STATUS_OK, can_signal_raw(&d, &f, &raw));
    TEST_ASSERT_EQUAL_HEX64(UINT64_C(0x0102030405060708), raw);
}

static void test_scaling_and_sign(void)
{
    static const uint8_t data[8] = { 0x00, 0xFE };
    can_frame_t          f = frame_of(0x123, 2, data);
    can_signal_def_t     d = sig(8, 8, CAN_BYTE_ORDER_INTEL);
    float                v;

    d.scale = 0.5f;
    d.offset = 10.0f;
    TEST_ASSERT_EQUAL(STATUS_OK, can_signal_decode(&d, &f, &v));
    TEST_ASSERT_EQUAL_FLOAT(0xFE * 0.5f + 10.0f, v);

    d.is_signed = true; /* 0xFE = -2 */
    TEST_ASSERT_EQUAL(STATUS_OK, can_signal_decode(&d, &f, &v));
    TEST_ASSERT_EQUAL_FLOAT(9.0f, v);
}

static void test_invalid_marker_and_short_frame(void)
{
    static const uint8_t data[8] = { 0xFF, 0x01 };
    can_frame_t          f = frame_of(0x123, 1, data);
    can_signal_def_t     d = sig(0, 8, CAN_BYTE_ORDER_INTEL);
    float                v;

    d.has_invalid = true;
    d.invalid_raw = 0xFF;
    TEST_ASSERT_EQUAL(STATUS_NOT_READY, can_signal_decode(&d, &f, &v));

    d = sig(8, 8, CAN_BYTE_ORDER_INTEL); /* needs byte 1, frame has 1 byte */
    TEST_ASSERT_EQUAL(STATUS_INVALID_ARG, can_signal_decode(&d, &f, &v));
    d = sig(15, 8, CAN_BYTE_ORDER_MOTOROLA);
    TEST_ASSERT_EQUAL(STATUS_INVALID_ARG, can_signal_decode(&d, &f, &v));
}

static void test_bad_layout_rejected(void)
{
    can_frame_t      f = frame_of(0x123, 8, NULL);
    can_signal_def_t d = sig(60, 8, CAN_BYTE_ORDER_INTEL); /* runs past bit 63 */
    uint64_t         raw;

    TEST_ASSERT_EQUAL(STATUS_INVALID_ARG, can_signal_raw(&d, &f, &raw));
    d = sig(59, 8, CAN_BYTE_ORDER_MOTOROLA); /* byte 7, then past the end */
    TEST_ASSERT_EQUAL(STATUS_INVALID_ARG, can_signal_raw(&d, &f, &raw));
    d = sig(0, 0, CAN_BYTE_ORDER_INTEL);
    TEST_ASSERT_EQUAL(STATUS_INVALID_ARG, can_signal_raw(&d, &f, &raw));
}

static void round_trip(can_signal_def_t d, float value)
{
    can_frame_t f = frame_of(d.id, 0, NULL);
    float       back;

    memset(f.data, 0xA5, sizeof(f.data)); /* bits outside the signal must survive */
    TEST_ASSERT_EQUAL(STATUS_OK, can_signal_encode(&d, value, &f));
    f.dlc = 8;
    TEST_ASSERT_EQUAL(STATUS_OK, can_signal_decode(&d, &f, &back));
    TEST_ASSERT_FLOAT_WITHIN(d.scale / 2.0f + 1e-4f, value, back);
}

static void test_encode_round_trip(void)
{
    can_signal_def_t d = sig(12, 13, CAN_BYTE_ORDER_INTEL);

    d.scale = 0.25f;
    d.offset = -40.0f;
    round_trip(d, 87.25f);
    round_trip(d, -40.0f);

    d = sig(13, 13, CAN_BYTE_ORDER_MOTOROLA);
    d.scale = 0.1f;
    round_trip(d, 123.4f);

    d = sig(4, 10, CAN_BYTE_ORDER_MOTOROLA);
    d.is_signed = true;
    round_trip(d, -300.0f);
    round_trip(d, 511.0f);
}

static void test_encode_keeps_other_bits_and_clamps(void)
{
    can_signal_def_t d = sig(8, 8, CAN_BYTE_ORDER_INTEL);
    can_frame_t      f = frame_of(0x123, 0, NULL);
    uint64_t         raw;

    memset(f.data, 0x5A, sizeof(f.data));
    TEST_ASSERT_EQUAL(STATUS_OK, can_signal_encode(&d, 300.0f, &f));
    TEST_ASSERT_EQUAL_UINT8(2, f.dlc); /* grown to cover byte 1 */
    TEST_ASSERT_EQUAL_HEX8(0x5A, f.data[0]);
    TEST_ASSERT_EQUAL_HEX8(0xFF, f.data[1]); /* 300 does not fit: clamped to 255 */
    TEST_ASSERT_EQUAL_HEX8(0x5A, f.data[2]);

    TEST_ASSERT_EQUAL(STATUS_OK, can_signal_encode(&d, -5.0f, &f));
    TEST_ASSERT_EQUAL(STATUS_OK, can_signal_raw(&d, &f, &raw));
    TEST_ASSERT_EQUAL_HEX64(0, raw);
}

static const can_signal_def_t s_table[] = {
    { .signal = VEHICLE_SPEED, .id = 0x100, .start_bit = 0, .length = 16,
      .byte_order = CAN_BYTE_ORDER_INTEL, .scale = 0.01f, .timeout_ms = 300 },
    { .signal = VEHICLE_ENGINE_RPM, .id = 0x100, .start_bit = 23, .length = 16,
      .byte_order = CAN_BYTE_ORDER_MOTOROLA, .scale = 0.25f, .timeout_ms = 300 },
    { .signal = VEHICLE_FUEL_LEVEL, .id = 0x200, .start_bit = 0, .length = 8,
      .byte_order = CAN_BYTE_ORDER_INTEL, .scale = 0.5f, .timeout_ms = 3000,
      .has_invalid = true, .invalid_raw = 0xFF },
};
static const vehicle_def_t s_vehicle = { "test", 500000u, s_table,
                                         sizeof(s_table) / sizeof(s_table[0]) };

static void test_decode_frame_feeds_vehicle_data(void)
{
    static const uint8_t d100[8] = { 0x10, 0x27, 0x2E, 0xE0 }; /* 10000 -> 100 km/h, 0x2EE0 -> 3000 */
    static const uint8_t d200_invalid[8] = { 0xFF };
    can_frame_t          f = frame_of(0x100, 4, d100);
    float                v;

    TEST_ASSERT_EQUAL(STATUS_OK, can_decode_check(&s_vehicle, NULL));
    TEST_ASSERT_EQUAL_size_t(2, can_decode_frame(&s_vehicle, &f));
    TEST_ASSERT_EQUAL(STATUS_OK, vehicle_data_get(VEHICLE_SPEED, &v));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 100.0f, v);
    TEST_ASSERT_EQUAL(STATUS_OK, vehicle_data_get(VEHICLE_ENGINE_RPM, &v));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 3000.0f, v);

    f.extended = true; /* same number, other ID space: not ours */
    TEST_ASSERT_EQUAL_size_t(0, can_decode_frame(&s_vehicle, &f));
    f = frame_of(0x7FF, 4, d100);
    TEST_ASSERT_EQUAL_size_t(0, can_decode_frame(&s_vehicle, &f));

    f = frame_of(0x200, 1, d200_invalid);
    TEST_ASSERT_EQUAL_size_t(1, can_decode_frame(&s_vehicle, &f));
    TEST_ASSERT_EQUAL(STATUS_NOT_READY, vehicle_data_get(VEHICLE_FUEL_LEVEL, &v));

    test_clock_advance_ms(301);
    TEST_ASSERT_EQUAL(STATUS_TIMEOUT, vehicle_data_get(VEHICLE_SPEED, &v));
}

static void test_check_finds_overlap(void)
{
    can_signal_def_t bad[3];
    vehicle_def_t    v = { "bad", 500000u, bad, 3 };
    size_t           index = 99;

    bad[0] = sig(7, 8, CAN_BYTE_ORDER_MOTOROLA);  /* byte 0 */
    bad[1] = sig(15, 8, CAN_BYTE_ORDER_MOTOROLA); /* byte 1 */
    bad[2] = sig(12, 4, CAN_BYTE_ORDER_INTEL);    /* high nibble of byte 1: overlaps [1] */
    TEST_ASSERT_EQUAL(STATUS_INVALID_ARG, can_decode_check(&v, &index));
    TEST_ASSERT_EQUAL_size_t(2, index);

    bad[2].id = 0x124; /* other frame: fine */
    TEST_ASSERT_EQUAL(STATUS_OK, can_decode_check(&v, NULL));

    bad[1].scale = 0.0f;
    TEST_ASSERT_EQUAL(STATUS_INVALID_ARG, can_decode_check(&v, &index));
    TEST_ASSERT_EQUAL_size_t(1, index);

    bad[1].scale = 1.0f;
    bad[0].id = 0x800; /* not an 11-bit ID */
    TEST_ASSERT_EQUAL(STATUS_INVALID_ARG, can_decode_check(&v, &index));
    TEST_ASSERT_EQUAL_size_t(0, index);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_intel_raw);
    RUN_TEST(test_motorola_raw);
    RUN_TEST(test_full_64_bits);
    RUN_TEST(test_scaling_and_sign);
    RUN_TEST(test_invalid_marker_and_short_frame);
    RUN_TEST(test_bad_layout_rejected);
    RUN_TEST(test_encode_round_trip);
    RUN_TEST(test_encode_keeps_other_bits_and_clamps);
    RUN_TEST(test_decode_frame_feeds_vehicle_data);
    RUN_TEST(test_check_finds_overlap);
    return UNITY_END();
}
