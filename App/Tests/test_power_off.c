/**
 * @file    test_power_off.c
 * @brief   Turning off, on the whole calculator: [2nd][OFF] and APD
 *          (guidebook p. 1-4). The hardware off itself is the platform's
 *          (power.c on the board; test_power_logic.c for its decisions).
 */

#include <string.h>
#include "unity.h"
#include "ui_test.h"
#include "platform.h"
#include "platform_test.h"
#include "app_common.h"
#include "mode_dispatcher.h"

void setUp(void) { UiTest_Start(); }
void tearDown(void) {}

static bool state_saved(void)
{
    static const uint8_t erased[16] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
                                       0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    return memcmp(Platform_StoreRead(PLATFORM_STORE_STATE), erased, sizeof erased) != 0;
}

static void test_apd_leaves_everything_as_it_was(void)
{
    UiTest_Press("Y= 2nd");
    CalcMode_t before = UiTest_Mode();
    int        offs   = PlatformTest_PowerOffCount();
    Dispatch_AutoPowerDown();
    TEST_ASSERT_EQUAL_INT(offs + 1, PlatformTest_PowerOffCount());
    TEST_ASSERT_EQUAL_INT_MESSAGE(before, UiTest_Mode(), "exactly as you left it (p. 1-4)");
}

static void test_apd_saves_first(void)
{
    PlatformTest_Reset();
    TEST_ASSERT_FALSE(state_saved());
    Dispatch_AutoPowerDown();
    TEST_ASSERT_TRUE_MESSAGE(state_saved(), "a long off ends in a cold boot: the data must be saved");
}

static void test_2nd_off_saves_and_goes_home(void)
{
    PlatformTest_Reset();
    int offs = PlatformTest_PowerOffCount();
    UiTest_Press("Y= 2nd");
    Dispatch_Token(TOKEN_ON);
    TEST_ASSERT_EQUAL_INT(offs + 1, PlatformTest_PowerOffCount());
    TEST_ASSERT_TRUE(state_saved());
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), "the Home screen on the next ON (p. 1-4)");
}

static void test_on_alone_doesnt_turn_off(void)
{
    int offs = PlatformTest_PowerOffCount();
    Dispatch_Token(TOKEN_ON);
    TEST_ASSERT_EQUAL_INT(offs, PlatformTest_PowerOffCount());
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_apd_leaves_everything_as_it_was);
    RUN_TEST(test_apd_saves_first);
    RUN_TEST(test_2nd_off_saves_and_goes_home);
    RUN_TEST(test_on_alone_doesnt_turn_off);
    return UNITY_END();
}
