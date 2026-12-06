/**
 * @file    test_first_boot.c
 * @brief   The calculator as it starts with no saved data: a new board, or
 *          saved data that failed its check. Every other suite RESETs first
 *          (UiTest_Start), which hides what boot alone leaves behind.
 *
 * Each test boots (once, in this process) and must not RESET: the first one
 * to run sees the true first boot, so keep the suite to that one state.
 */
#include "unity.h"
#include "ui_test.h"
#include "ui_mode.h"
#include "calc_state.h"

void setUp(void) { UiTest_Boot(); }
void tearDown(void) {}

/* MODE highlights the settings in use (p. 1-14); at first boot those are the
 * defaults RESET also gives (p. 1-28): the first of every row, Radian too. */
static void test_mode_screen_shows_the_settings_in_use(void)
{
    uint8_t committed[MODE_ROW_COUNT];
    UiMode_GetCommittedArray(committed, MODE_ROW_COUNT);
    for (int row = 0; row < MODE_ROW_COUNT; row++)
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, committed[row], "MODE row not at its first (default) setting");
    TEST_ASSERT_FALSE(CalcState_Get()->degrees);
}

/* Selecting the angle setting the MODE screen highlights keeps the calculator
 * as it was: sin 90 is still taken in radians. */
static void test_entering_the_highlighted_angle_changes_nothing(void)
{
    UiTest_Press("MODE DOWN DOWN ENTER 2nd CLEAR");
    UiTest_Press("SIN 9 0 ENTER");
    TEST_ASSERT_EQUAL_STRING(".8939966636", UiTest_LastResult());
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_mode_screen_shows_the_settings_in_use);
    RUN_TEST(test_entering_the_highlighted_angle_changes_nothing);
    return UNITY_END();
}
