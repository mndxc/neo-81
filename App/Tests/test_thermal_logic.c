/**
 * @file    test_thermal_logic.c
 * @brief   The temperature guard: the MCU sensor's reading to °C, and the
 *          charging limits with their hysteresis (hardware/THERMAL.md).
 */

#include "unity.h"
#include "thermal_logic.h"

void setUp(void) {}
void tearDown(void) {}

/* Typical values: V30 0.62 V and 2 mV/°C at 3.3 V, 16-bit [ST-DS T92];
 * VREFINT 1.216 V. */
static const thermal_cal_t CAL = {.ts_cal1 = 12313, .ts_cal2 = 15490, .cal2_temp_c = 110, .vrefint_cal = 24150};

static uint32_t at_vdda(uint32_t raw_at_3v3, uint32_t vdda_mv)
{
    return (raw_at_3v3 * 3300u + vdda_mv / 2u) / vdda_mv;
}

static void test_the_calibration_points_read_back(void)
{
    TEST_ASSERT_EQUAL_INT32(300, thermal_die_c10(CAL.ts_cal1, CAL.vrefint_cal, &CAL));
    TEST_ASSERT_EQUAL_INT32(1100, thermal_die_c10(CAL.ts_cal2, CAL.vrefint_cal, &CAL));
    TEST_ASSERT_EQUAL_INT32(700, thermal_die_c10((CAL.ts_cal1 + CAL.ts_cal2) / 2u, CAL.vrefint_cal, &CAL));
    TEST_ASSERT_EQUAL_INT32_MESSAGE(200, thermal_die_c10(CAL.ts_cal1 - 397u, CAL.vrefint_cal, &CAL),
                                    "below 30 °C: 10 °C is ≈ 397 counts");
}

static void test_vrefint_cancels_vdda(void)
{
    /* +3V3 is 3.15 V on this board: every reading is 3300 / 3150 higher. */
    uint32_t vref = at_vdda(CAL.vrefint_cal, 3150);
    TEST_ASSERT_INT32_WITHIN(1, 300, thermal_die_c10(at_vdda(CAL.ts_cal1, 3150), vref, &CAL));
    TEST_ASSERT_INT32_WITHIN(1, 450, thermal_die_c10(at_vdda(CAL.ts_cal1 + 596u, 3150), vref, &CAL));
    TEST_ASSERT_UINT32_WITHIN(1, 3150, thermal_vdda_mv(vref, CAL.vrefint_cal));
    TEST_ASSERT_EQUAL_UINT32(0, thermal_vdda_mv(0, CAL.vrefint_cal));
}

static void test_cal2_temperature_sets_the_slope(void)
{
    thermal_cal_t c = CAL;
    c.cal2_temp_c   = 130; /* the HAL's value for revision V */
    TEST_ASSERT_EQUAL_INT32(1300, thermal_die_c10(c.ts_cal2, c.vrefint_cal, &c));
    TEST_ASSERT_TRUE_MESSAGE(thermal_die_c10(CAL.ts_cal1 + 596u, CAL.vrefint_cal, &c) >
                                 thermal_die_c10(CAL.ts_cal1 + 596u, CAL.vrefint_cal, &CAL),
                             "130 reads higher than 110 above 30 °C: the guard trips early, not late");
}

static void test_blank_or_inverted_calibration_is_refused(void)
{
    TEST_ASSERT_TRUE(thermal_cal_ok(&CAL));
    thermal_cal_t c = CAL;
    c.ts_cal1       = 0xFFFF;
    TEST_ASSERT_FALSE(thermal_cal_ok(&c));
    c         = CAL;
    c.ts_cal2 = CAL.ts_cal1;
    TEST_ASSERT_FALSE(thermal_cal_ok(&c));
    c             = CAL;
    c.vrefint_cal = 0;
    TEST_ASSERT_FALSE(thermal_cal_ok(&c));
}

static void test_charging_stops_hot_and_resumes_5_degrees_cooler(void)
{
    thermal_guard_t g;
    thermal_guard_init(&g);
    TEST_ASSERT_TRUE_MESSAGE(g.charge_ok, "allowed before any reading");
    thermal_guard_step(&g, 449);
    TEST_ASSERT_TRUE(g.charge_ok);
    thermal_guard_step(&g, 450);
    TEST_ASSERT_FALSE_MESSAGE(g.charge_ok, "45 °C: stop");
    thermal_guard_step(&g, 420);
    TEST_ASSERT_FALSE_MESSAGE(g.charge_ok, "not back on at 42 °C");
    thermal_guard_step(&g, 400);
    TEST_ASSERT_TRUE_MESSAGE(g.charge_ok, "back on at 40 °C");
}

static void test_charging_stops_cold_and_resumes_at_5(void)
{
    thermal_guard_t g;
    thermal_guard_init(&g);
    thermal_guard_step(&g, 20);
    TEST_ASSERT_TRUE(g.charge_ok);
    thermal_guard_step(&g, 19);
    TEST_ASSERT_FALSE_MESSAGE(g.charge_ok, "below 2 °C: stop");
    thermal_guard_step(&g, 40);
    TEST_ASSERT_FALSE(g.charge_ok);
    thermal_guard_step(&g, 50);
    TEST_ASSERT_TRUE_MESSAGE(g.charge_ok, "back on at 5 °C");
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_the_calibration_points_read_back);
    RUN_TEST(test_vrefint_cancels_vdda);
    RUN_TEST(test_cal2_temperature_sets_the_slope);
    RUN_TEST(test_blank_or_inverted_calibration_is_refused);
    RUN_TEST(test_charging_stops_hot_and_resumes_5_degrees_cooler);
    RUN_TEST(test_charging_stops_cold_and_resumes_at_5);
    return UNITY_END();
}
