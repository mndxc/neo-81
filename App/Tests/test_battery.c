/**
 * @file    test_battery.c
 * @brief   The low-battery warning (ui_battery.c; DEVIATIONS "Low-battery
 *          warning"), on the whole calculator.
 */

#include "unity.h"
#include "ui_test.h"
#include "platform_test.h"
#include "ui_palette.h"
#include "lvgl.h"

/* On the battery's outline, and in the busy box to its right. */
#define OUTLINE_X 290
#define OUTLINE_Y 4
#define BUSY_X    313
#define BUSY_Y    8

void setUp(void)
{
    PlatformTest_SetBatteryLow(false);
    UiTest_Start();
}
void tearDown(void) {}

static uint16_t amber(void) { return lv_color_to_u16(lv_color_hex(COLOR_AMBER)); }

/* The check runs once a second; a key press here takes 50 ms. */
static void wait_a_second(void)
{
    for (int i = 0; i < 24; i++)
        UiTest_Press("UP");
}

static void test_shows_while_low_and_goes(void)
{
    wait_a_second();
    TEST_ASSERT_NOT_EQUAL(amber(), UiTest_Pixel(OUTLINE_X, OUTLINE_Y));
    PlatformTest_SetBatteryLow(true);
    wait_a_second();
    TEST_ASSERT_EQUAL_HEX16(amber(), UiTest_Pixel(OUTLINE_X, OUTLINE_Y));
    PlatformTest_SetBatteryLow(false);
    wait_a_second();
    TEST_ASSERT_NOT_EQUAL_MESSAGE(amber(), UiTest_Pixel(OUTLINE_X, OUTLINE_Y), "charging");
}

static void test_over_every_screen_and_blocks_no_key(void)
{
    PlatformTest_SetBatteryLow(true);
    wait_a_second();
    UiTest_Press("CLEAR 2 + 3 ENTER");
    TEST_ASSERT_EQUAL_STRING("5", UiTest_LastResult());
    TEST_ASSERT_EQUAL_HEX16(amber(), UiTest_Pixel(OUTLINE_X, OUTLINE_Y));
    UiTest_Press("MATH");
    TEST_ASSERT_EQUAL_HEX16(amber(), UiTest_Pixel(OUTLINE_X, OUTLINE_Y));
    UiTest_Press("CLEAR Y= X|T GRAPH");
    TEST_ASSERT_EQUAL_HEX16(amber(), UiTest_Pixel(OUTLINE_X, OUTLINE_Y));
}

static void test_leaves_the_busy_box_visible(void)
{
    PlatformTest_SetBatteryLow(true);
    wait_a_second();
    UiTest_WatchPixel(BUSY_X, BUSY_Y, amber());
    UiTest_Press("CLEAR 2 + 3 ENTER");
    TEST_ASSERT_TRUE(UiTest_WatchSeen());
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_shows_while_low_and_goes);
    RUN_TEST(test_over_every_screen_and_blocks_no_key);
    RUN_TEST(test_leaves_the_busy_box_visible);
    return UNITY_END();
}
