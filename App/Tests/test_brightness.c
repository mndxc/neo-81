/**
 * @file    test_brightness.c
 * @brief   [2nd][UP] / [2nd][DOWN]: the TI-81's contrast keys, adjusting the
 *          backlight on this board (guidebook p. 1-5; DEVIATIONS "Display
 *          contrast adjustment"). On the whole calculator.
 */

#include "unity.h"
#include "ui_test.h"
#include "platform_test.h"
#include "persist.h"
#include "ui_brightness.h"

void setUp(void) { UiTest_Start(); }
void tearDown(void) {}

/* Any white pixel in the upper-right corner, where the level digit shows. */
static bool indicator_shown(void)
{
    for (int y = 0; y < 30; y++)
        for (int x = 300; x < 320; x++)
            if (UiTest_Pixel(x, y) == 0xFFFF) return true;
    return false;
}

static void test_reset_gives_the_default_level(void)
{
    TEST_ASSERT_EQUAL_UINT8(BRIGHTNESS_DEFAULT, Brightness_Get());
    TEST_ASSERT_EQUAL_INT_MESSAGE(BRIGHTNESS_DEFAULT, PlatformTest_Brightness(),
                                  "the platform was told the level");
}

static void test_up_is_brighter_down_is_dimmer(void)
{
    UiTest_Press("2nd UP");
    TEST_ASSERT_EQUAL_UINT8(BRIGHTNESS_DEFAULT + 1u, Brightness_Get());
    TEST_ASSERT_EQUAL_INT(BRIGHTNESS_DEFAULT + 1, PlatformTest_Brightness());
    UiTest_Press("2nd DOWN 2nd DOWN");
    TEST_ASSERT_EQUAL_UINT8(BRIGHTNESS_DEFAULT - 1u, Brightness_Get());
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
}

static void test_level_stops_at_0_and_9(void)
{
    for (int i = 0; i < 12; i++)
        UiTest_Press("2nd UP");
    TEST_ASSERT_EQUAL_UINT8(9, Brightness_Get());
    for (int i = 0; i < 12; i++)
        UiTest_Press("2nd DOWN");
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, Brightness_Get(), "0 is dim, never dark: the AW9364's n = 16");
}

static void test_level_shows_while_adjusting_then_goes(void)
{
    TEST_ASSERT_FALSE(indicator_shown());
    UiTest_Press("2nd UP");
    TEST_ASSERT_TRUE_MESSAGE(indicator_shown(), "a 0-9 digit in the upper right (p. 1-5)");
    UiTest_Press("2nd DOWN");
    TEST_ASSERT_TRUE(indicator_shown());
    UiTest_Press("CLEAR");
    TEST_ASSERT_FALSE_MESSAGE(indicator_shown(), "the next other key removes it");
}

static void test_works_in_a_menu_without_moving_its_cursor(void)
{
    /* "at any time" (p. 1-5): in the MATH menu, with the cursor on 3:³,
     * 2nd UP must not move it (UP would select 2:³√(). */
    UiTest_Press("5 MATH DOWN DOWN 2nd UP");
    TEST_ASSERT_EQUAL_INT(MODE_MATH_MENU, UiTest_Mode());
    TEST_ASSERT_EQUAL_UINT8(BRIGHTNESS_DEFAULT + 1u, Brightness_Get());
    UiTest_Press("ENTER ENTER");
    TEST_ASSERT_EQUAL_STRING("125", UiTest_LastResult());
}

static void test_plain_arrows_still_move(void)
{
    UiTest_Press("UP DOWN");
    TEST_ASSERT_EQUAL_UINT8(BRIGHTNESS_DEFAULT, Brightness_Get());
}

static void test_level_survives_a_power_cycle(void)
{
    UiTest_Press("2nd UP 2nd UP");
    static PersistBlock_t block;
    Persist_BuildBlock(&block);
    TEST_ASSERT_TRUE(Persist_Save(&block));

    Brightness_Set(0); /* power off: the live level is gone */
    const PersistBlock_t *saved = Persist_Load();
    TEST_ASSERT_NOT_NULL(saved);
    Persist_ApplyBlock(saved);
    TEST_ASSERT_EQUAL_UINT8(BRIGHTNESS_DEFAULT + 2u, Brightness_Get());
    TEST_ASSERT_EQUAL_INT(BRIGHTNESS_DEFAULT + 2, PlatformTest_Brightness());
}

static void test_block_without_a_level_gives_the_default(void)
{
    /* A block saved before the level existed has 0 in its place. */
    static PersistBlock_t block;
    Persist_BuildBlock(&block);
    block.mode.brightness = 0;
    TEST_ASSERT_TRUE(Persist_Save(&block));
    Brightness_Set(9);
    Persist_ApplyBlock(Persist_Load());
    TEST_ASSERT_EQUAL_UINT8(BRIGHTNESS_DEFAULT, Brightness_Get());
}

static void test_reset_restores_the_default(void)
{
    /* "The contrast setting is set to the default" (p. 1-28). */
    UiTest_Press("2nd DOWN 2nd DOWN 2nd DOWN");
    UiTest_Press("2nd + 2");
    TEST_ASSERT_EQUAL_UINT8(BRIGHTNESS_DEFAULT, Brightness_Get());
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_reset_gives_the_default_level);
    RUN_TEST(test_up_is_brighter_down_is_dimmer);
    RUN_TEST(test_level_stops_at_0_and_9);
    RUN_TEST(test_level_shows_while_adjusting_then_goes);
    RUN_TEST(test_works_in_a_menu_without_moving_its_cursor);
    RUN_TEST(test_plain_arrows_still_move);
    RUN_TEST(test_level_survives_a_power_cycle);
    RUN_TEST(test_block_without_a_level_gives_the_default);
    RUN_TEST(test_reset_restores_the_default);
    return UNITY_END();
}
