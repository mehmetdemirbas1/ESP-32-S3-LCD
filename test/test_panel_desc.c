/*
 * Consistency of the HT0700EI02A descriptor against the limits of its
 * timing controller (EK79001 datasheet Rev 1.1, section 6.8.2; the same
 * table is in doc/hardware.md). Catches a typo in the descriptor before
 * it reaches the panel.
 */
#include "port/panel_desc.h"
#include "panels/ht0700ei02a.h"
#include "unity.h"

static const panel_desc_t *p = &g_panel_ht0700ei02a;

void setUp(void) {}
void tearDown(void) {}

static void test_resolution(void)
{
    TEST_ASSERT_EQUAL_UINT16(1024, p->timing.h_active);
    TEST_ASSERT_EQUAL_UINT16(600, p->timing.v_active);
    TEST_ASSERT_EQUAL_UINT8(8, p->bits_per_channel);
}

static void test_horizontal_timing_within_ic_limits(void)
{
    uint32_t total = panel_h_total(p);

    TEST_ASSERT_UINT32_WITHIN(0, 1344, total);            /* typical */
    TEST_ASSERT_TRUE(total >= 1114u && total <= 1400u);
    TEST_ASSERT_TRUE(p->timing.h_sync >= 1u && p->timing.h_sync <= 140u);
    /* The IC's back porch is measured from the start of the sync pulse: fixed 160. */
    TEST_ASSERT_EQUAL_UINT32(160, (uint32_t)p->timing.h_sync + p->timing.h_back_porch);
    TEST_ASSERT_TRUE(p->timing.h_front_porch >= 16u && p->timing.h_front_porch <= 216u);
}

static void test_vertical_timing_within_ic_limits(void)
{
    uint32_t total = panel_v_total(p);

    TEST_ASSERT_UINT32_WITHIN(0, 635, total);
    TEST_ASSERT_TRUE(total >= 610u && total <= 800u);
    TEST_ASSERT_TRUE(p->timing.v_sync >= 1u && p->timing.v_sync <= 20u);
    TEST_ASSERT_EQUAL_UINT32(23, (uint32_t)p->timing.v_sync + p->timing.v_back_porch);
    TEST_ASSERT_TRUE(p->timing.v_front_porch >= 1u && p->timing.v_front_porch <= 127u);
}

static void test_pixel_clock_range(void)
{
    TEST_ASSERT_EQUAL_UINT32(40800000, p->timing.pixel_clock_min_hz);
    TEST_ASSERT_EQUAL_UINT32(67200000, p->timing.pixel_clock_max_hz);
    TEST_ASSERT_TRUE(p->timing.pixel_clock_min_hz <= p->timing.pixel_clock_typ_hz);
    TEST_ASSERT_TRUE(p->timing.pixel_clock_typ_hz <= p->timing.pixel_clock_max_hz);
}

static void test_typical_clock_gives_60_hz(void)
{
    uint32_t refresh_mhz = panel_refresh_mhz(p, p->timing.pixel_clock_typ_hz);

    /* 51.2 MHz / (1344 * 635) = 59.99 Hz */
    TEST_ASSERT_UINT32_WITHIN(500, 60000, refresh_mhz);
}

static void test_refresh_helper(void)
{
    /* The 25 MHz bring-up clock: 25e6 / (1344 * 635) = 29.29 Hz */
    TEST_ASSERT_UINT32_WITHIN(10, 29293, panel_refresh_mhz(p, 25000000));
    TEST_ASSERT_EQUAL_UINT32(0, panel_refresh_mhz(p, 0));
}

static void test_polarities(void)
{
    TEST_ASSERT_FALSE(p->timing.hsync_active_high);
    TEST_ASSERT_FALSE(p->timing.vsync_active_high);
    TEST_ASSERT_TRUE(p->timing.de_active_high);
}

static void test_power_sequence_meets_minimums(void)
{
    /* RSTB pulse min 50 us; reset released at least 1 ms after VDD. */
    TEST_ASSERT_TRUE(p->power_seq.reset_pulse_ms >= 1u);
    TEST_ASSERT_TRUE(p->power_seq.reset_to_signals_ms >= 1u);
    /* Backlight only after several frames of stable video. */
    TEST_ASSERT_TRUE(p->power_seq.signals_to_backlight_ms >= 50u);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_resolution);
    RUN_TEST(test_horizontal_timing_within_ic_limits);
    RUN_TEST(test_vertical_timing_within_ic_limits);
    RUN_TEST(test_pixel_clock_range);
    RUN_TEST(test_typical_clock_gives_60_hz);
    RUN_TEST(test_refresh_helper);
    RUN_TEST(test_polarities);
    RUN_TEST(test_power_sequence_meets_minimums);
    return UNITY_END();
}
