/**
 * @file    test_power_logic.c
 * @brief   The low-power off's decisions: APD, wakes from Stop, the drop to
 *          Standby, and the boot kind [IC_GUIDE §9; guidebook p. 1-4].
 */

#include "unity.h"
#include "power_logic.h"

void setUp(void) {}
void tearDown(void) {}

static void test_apd_after_five_minutes_unless_a_program_runs(void)
{
    /* "about five minutes" (guidebook p. 1-4), as a number, not APD_MS: a
     * test written in APD_MS passes whatever APD_MS is. */
    TEST_ASSERT_FALSE(apd_due(5u * 60u * 1000u - 1u, false));
    TEST_ASSERT_TRUE(apd_due(5u * 60u * 1000u, false));
    TEST_ASSERT_FALSE_MESSAGE(apd_due(APD_MS * 3u, true), "a running program keeps it on");
}

static void test_on_resumes_even_with_the_timer(void)
{
    off_state_t st;
    off_begin(&st);
    TEST_ASSERT_EQUAL_INT(OFF_RESUME, off_wake(&st, true, false));
    TEST_ASSERT_EQUAL_INT(OFF_RESUME, off_wake(&st, true, true));
}

static void test_a_stray_wake_goes_back_to_stop(void)
{
    off_state_t st;
    off_begin(&st);
    TEST_ASSERT_EQUAL_INT(OFF_STOP_AGAIN, off_wake(&st, false, false));
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0, st.stopped_s, "not counted as time");
}

static void test_standby_after_the_stop_time(void)
{
    off_state_t st;
    off_begin(&st);
    uint32_t checks = OFF_STANDBY_AFTER_S / OFF_CHECK_S;
    for (uint32_t i = 1; i < checks; i++)
        TEST_ASSERT_EQUAL_INT(OFF_CHECK_THEN_STOP, off_wake(&st, false, true));
    TEST_ASSERT_EQUAL_INT(OFF_CHECK_THEN_STANDBY, off_wake(&st, false, true));
    off_begin(&st);
    TEST_ASSERT_EQUAL_INT_MESSAGE(OFF_CHECK_THEN_STOP, off_wake(&st, false, true), "a new off starts over");
}

static void test_boot_kind(void)
{
    TEST_ASSERT_EQUAL_INT(BOOT_TIMER_CHECK, boot_kind(true, true, false, false));
    TEST_ASSERT_EQUAL_INT_MESSAGE(BOOT_NORMAL, boot_kind(false, true, false, false), "not from Standby");
    TEST_ASSERT_EQUAL_INT_MESSAGE(BOOT_NORMAL, boot_kind(true, false, true, false), "ON woke it");
    TEST_ASSERT_EQUAL_INT_MESSAGE(BOOT_NORMAL, boot_kind(true, true, true, false), "ON and the timer together");
    TEST_ASSERT_EQUAL_INT_MESSAGE(BOOT_NORMAL, boot_kind(true, true, false, true), "ON held during the check");
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_apd_after_five_minutes_unless_a_program_runs);
    RUN_TEST(test_on_resumes_even_with_the_timer);
    RUN_TEST(test_a_stray_wake_goes_back_to_stop);
    RUN_TEST(test_standby_after_the_stop_time);
    RUN_TEST(test_boot_kind);
    return UNITY_END();
}
