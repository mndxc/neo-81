/**
 * @file    ui_math_menu.h
 * @brief   MATH (MATH/NUM/HYP/PRB) and TEST menu UI — initialization,
 *          display-update, and token handler declarations.
 *
 * Both menus are part of the calculator UI super-module.
 */

#ifndef APP_UI_MATH_MENU_H
#define APP_UI_MATH_MENU_H

#include "app_common.h"
#include "lvgl.h"

/*---------------------------------------------------------------------------
 * Screen show/hide API (caller holds Platform_LvglLock)
 *---------------------------------------------------------------------------*/
void Math_ShowScreen(void);
void Math_HideScreen(void);
void Test_ShowScreen(void);
void Test_HideScreen(void);

/*---------------------------------------------------------------------------
 * Public API
 *---------------------------------------------------------------------------*/

/** Creates the MATH/NUM/HYP/PRB menu screen (hidden at start). */
void Math_Init(void);

/** Creates the TEST menu screen (hidden at start). */
void Test_Init(void);

/** Redraws the MATH menu display from current state. Must be called under Platform_LvglLock(). */
void Math_UpdateDisplay(void);

/** Token handler for MODE_MATH_MENU. Returns true to consume token. */
bool Math_HandleKey(Token_t t);

/** Token handler for MODE_TEST_MENU. Returns true to consume token. */
bool Test_HandleKey(Token_t t);

/**
 * @brief Initialises MATH menu state and shows the screen.
 * Called from Ui_MenuOpen() while already holding Platform_LvglLock().
 */
void Math_MenuOpen(CalcMode_t return_to);

/**
 * @brief Initialises TEST menu state and shows the screen.
 * Called from Ui_MenuOpen() while already holding Platform_LvglLock().
 */
void Test_MenuOpen(CalcMode_t return_to);

/**
 * @brief Resets MATH menu state and returns the saved return mode.
 * Called from Ui_MenuClose(). Does not touch LVGL visibility.
 */
CalcMode_t Math_MenuClose(void);

/**
 * @brief Resets TEST menu state and returns the saved return mode.
 * Called from Ui_MenuClose(). Does not touch LVGL visibility.
 */
CalcMode_t Test_MenuClose(void);

#endif /* APP_UI_MATH_MENU_H */
