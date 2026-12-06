/**
 * @file    ui_test.c
 * @brief   The whole calculator, headless, for tests (see ui_test.h).
 */

#include <stdio.h>
#include "unity.h"
#include "lvgl.h"
#include "ui_test.h"
#include "key_names.h"
#include "calc_history.h"
#include "calculator_core.h"
#include "ui_main_display.h"
#include "mode_dispatcher.h"
#include "platform_test.h"

static uint32_t s_now_ms;
static uint32_t now_ms(void) { return s_now_ms; }

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *px)
{
    (void)area;
    (void)px;
    lv_display_flush_ready(display);
}

static uint16_t s_frame[320 * 240];   /* the screen, RGB565 */

uint16_t UiTest_Pixel(int x, int y) { return s_frame[y * 320 + x]; }

static void boot(void)
{
    lv_init();
    lv_tick_set_cb(now_ms);
    lv_display_t *display = lv_display_create(320, 240);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, s_frame, NULL, sizeof(s_frame), LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(display, flush);
    PlatformTest_Reset();
    App_UiInit();
}

/* What the calculator task and the render loop do after a key press. */
static void after_key(void)
{
    Token_t t;
    while (PlatformTest_PopToken(&t))
        Dispatch_Token(t);
    s_now_ms += 50;
    lv_timer_handler();
}

void UiTest_Press(const char *keys)
{
    const char *bad = KeyNames_PressAll(keys, after_key);
    if (bad != NULL) {
        char msg[48];
        snprintf(msg, sizeof(msg), "no key named \"%s\"", bad);
        TEST_FAIL_MESSAGE(msg);
    }
}

void UiTest_Repeat(void)
{
    Dispatch_RepeatKey();
    after_key();
}

void UiTest_Boot(void)
{
    static bool booted;
    if (!booted) {
        boot();
        booted = true;
    }
}

void UiTest_Start(void)
{
    UiTest_Boot();
    UiTest_Press("2nd CLEAR 2nd + 2 CLEAR");   /* QUIT, RESET → 2:Reset, CLEAR */
}

const char *UiTest_LastResult(void)
{
    if (CalcHistory_GetScreenCount() == 0) return "";
    uint8_t newest = (uint8_t)((CalcHistory_GetCount() - 1u) % HISTORY_LINE_COUNT);
    return CalcHistory_GetEntry(newest)->result;
}

const char *UiTest_ScreenRow(int row) { return UiDisplay_GetRowText((uint8_t)row); }

CalcMode_t UiTest_Mode(void) { return Calc_GetMode(); }
