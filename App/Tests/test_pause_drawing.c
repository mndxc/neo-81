/**
 * @file    test_pause_drawing.c
 * @brief   UiDisplay_PauseDrawing: what the console's lcd pattern needs. The
 *          test pattern stays on the panel although the cursor blinks and
 *          keys are pressed, until lcd redraw.
 */

#include <string.h>
#include "unity.h"
#include "ui_test.h"
#include "platform.h"
#include "ui_main_display.h"

static uint16_t s_before[320 * 240];

void setUp(void) { UiTest_Start(); }
void tearDown(void) {}

static void pause_drawing(bool pause)
{
    Platform_LvglLock();
    UiDisplay_PauseDrawing(pause);
    Platform_LvglUnlock();
}

static void take(void)
{
    for (int y = 0; y < 240; y++)
        for (int x = 0; x < 320; x++)
            s_before[y * 320 + x] = UiTest_Pixel(x, y);
}

static int changed(void)
{
    int n = 0;
    for (int y = 0; y < 240; y++)
        for (int x = 0; x < 320; x++)
            n += s_before[y * 320 + x] != UiTest_Pixel(x, y);
    return n;
}

static void test_nothing_is_drawn_until_resumed(void)
{
    UiTest_Press("1");
    pause_drawing(true);
    take();
    /* 13 keys at 50 ms: past a cursor blink (530 ms), and a busy box */
    UiTest_Press("+ 2 ENTER 3 4 5 6 7 8 9 0 1 2");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, changed(), "the pattern stays");
    pause_drawing(false);
    UiTest_Press("3");
    TEST_ASSERT_GREATER_THAN_INT_MESSAGE(0, changed(), "the keys pressed meanwhile show");
    TEST_ASSERT_EQUAL_STRING("3", UiTest_LastResult());
}

static void test_twice_is_once(void)
{
    pause_drawing(true);
    pause_drawing(true); /* lcd pattern again */
    pause_drawing(false);
    pause_drawing(false); /* lcd redraw again */
    take();
    UiTest_Press("8");
    TEST_ASSERT_GREATER_THAN_INT(0, changed());
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_nothing_is_drawn_until_resumed);
    RUN_TEST(test_twice_is_once);
    return UNITY_END();
}
