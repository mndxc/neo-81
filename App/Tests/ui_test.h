/**
 * @file    ui_test.h
 * @brief   Drive the whole calculator from a test: the real UI on the real
 *          LVGL, drawing to a headless 320 × 240 display.
 *
 * Every App/Src module is linked as the firmware builds it; only the
 * platform (platform_test.c) differs. Keys go in through the keypad's own
 * entry point, Dispatch_HardwareKey(), and every key is followed by an LVGL
 * refresh, so the drawing code runs too (and under the sanitizers in CI).
 */
#ifndef UI_TEST_H
#define UI_TEST_H

#include "app_common.h"

/** A fresh calculator: boots the UI on first use, then QUIT, RESET all memory, CLEAR. */
void UiTest_Start(void);

/** Boots the UI on first use and nothing more: the calculator as it starts
 *  with no saved data (each suite is its own process, so the first call is a
 *  true first boot). UiTest_Start() then RESETs as usual. */
void UiTest_Boot(void);

/** Press space-separated keys by name (key_names.h): "2nd x^2 1 6 ENTER". */
void UiTest_Press(const char *keys);

/** The last key pressed is held long enough to repeat once (the keypad's
 *  auto-repeat, Dispatch_RepeatKey), then the refresh as for a press. */
void UiTest_Repeat(void);

/** Press, for each character of @p text, the key that types it in alpha:
 *  A–Z, space, '"' and θ (UTF-8). No ALPHA is pressed: in alpha-lock each
 *  key types its letter; otherwise press ALPHA before each yourself. */
void UiTest_PressAlphaKeys(const char *text);

/** Every visible label on the screen, top to bottom as created, one per
 *  line: what the screen shows, for menus and editors without their own
 *  reader. */
const char *UiTest_ScreenText(void);

/** The result line of the newest entry on the home screen ("" when the screen is clear). */
const char *UiTest_LastResult(void);

/** The text of home-screen line @p row (0 = top), as last drawn. */
const char *UiTest_ScreenRow(int row);

/** The mode the calculator is in (which screen or menu has the keys). */
CalcMode_t UiTest_Mode(void);

/** The screen pixel at (x, y), RGB565, as last drawn. */
uint16_t UiTest_Pixel(int x, int y);

/** From now on, watch pixel (x, y) for @p color (RGB565): every refresh
 *  counts, also those in the middle of a key's work, which UiTest_Pixel
 *  can't see. */
void UiTest_WatchPixel(int x, int y, uint16_t color);

/** Whether a refresh since UiTest_WatchPixel() drew the watched pixel in its color. */
bool UiTest_WatchSeen(void);

#endif /* UI_TEST_H */
