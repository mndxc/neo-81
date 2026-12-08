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
#include "keypad_map.h"
#include <string.h>

static uint32_t s_now_ms;
static uint32_t now_ms(void) { return s_now_ms; }

static uint16_t s_frame[320 * 240];   /* the screen, RGB565 */

/* UiTest_WatchPixel: one pixel, the color looked for, whether a refresh drew it. */
static struct {
    int      x, y;
    uint16_t color;
    bool     seen;
} s_watch = {-1, -1, 0, false};

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *px)
{
    (void)px;
    if (s_watch.x >= area->x1 && s_watch.x <= area->x2 && s_watch.y >= area->y1 && s_watch.y <= area->y2 &&
        s_frame[s_watch.y * 320 + s_watch.x] == s_watch.color)
        s_watch.seen = true;
    lv_display_flush_ready(display);
}

void UiTest_WatchPixel(int x, int y, uint16_t color)
{
    s_watch.x     = x;
    s_watch.y     = y;
    s_watch.color = color;
    s_watch.seen  = false;
}

bool UiTest_WatchSeen(void) { return s_watch.seen; }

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

void UiTest_PressAlphaKeys(const char *text)
{
    for (const char *p = text; *p != '\0'; p++) {
        Token_t want;
        if (*p >= 'A' && *p <= 'Z') want = (Token_t)(TOKEN_A + (*p - 'A'));
        else if (*p == ' ') want = TOKEN_SPACE;
        else if (*p == '"') want = TOKEN_QUOTES;
        else if ((unsigned char)p[0] == 0xCE && (unsigned char)p[1] == 0xB8) want = TOKEN_THETA, p++;
        else TEST_FAIL_MESSAGE("UiTest_PressAlphaKeys: no alpha key for that character");
        uint32_t id = 1;
        while (id < TI81_LookupTable_Size && TI81_LookupTable[id].alpha != (uint8_t)want)
            id++;
        TEST_ASSERT_TRUE_MESSAGE(id < TI81_LookupTable_Size, "UiTest_PressAlphaKeys: key not found");
        Dispatch_HardwareKey((uint8_t)id);
        after_key();
    }
}

static char   s_text[4096];
static size_t s_text_len;

static void collect_labels(lv_obj_t *obj)
{
    if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN)) return;
    if (lv_obj_check_type(obj, &lv_label_class)) {
        const char *t = lv_label_get_text(obj);
        if (t != NULL && t[0] != '\0') {
            int n = snprintf(s_text + s_text_len, sizeof s_text - s_text_len, "%s\n", t);
            if (n > 0 && (size_t)n < sizeof s_text - s_text_len) s_text_len += (size_t)n;
        }
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(obj); i++)
        collect_labels(lv_obj_get_child(obj, (int32_t)i));
}

const char *UiTest_ScreenText(void)
{
    s_text_len = 0;
    s_text[0]  = '\0';
    collect_labels(lv_screen_active());
    return s_text;
}

const char *UiTest_LastResult(void)
{
    if (CalcHistory_GetScreenCount() == 0) return "";
    uint8_t newest = (uint8_t)((CalcHistory_GetCount() - 1u) % HISTORY_LINE_COUNT);
    return CalcHistory_GetEntry(newest)->result;
}

const char *UiTest_ScreenRow(int row) { return UiDisplay_GetRowText((uint8_t)row); }

CalcMode_t UiTest_Mode(void) { return Calc_GetMode(); }
