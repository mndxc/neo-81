/**
 * @file    ui_vars.h
 * @brief   VARS menu UI — initialization, display-update, and token handler
 *          declarations.
 *
 * Five-tab menu opened by the VARS key:
 *   XY  — statistics summary variables (n, x̄, Sx, σx, ȳ, Sy, σy)
 *   Σ   — summation variables (Σx, Σx², Σy, Σy², Σxy)
 *   LR  — linear regression variables (a, b, r, RegEQ)
 *   DIM — matrix dimension variables (Arow, Acol, Brow, Bcol, Crow, Ccol)
 *   RNG — window range variables (Xmin..Tstep, 10 items with scroll)
 *
 * Selecting an item inserts its current numeric value into the expression
 * buffer (or the Y= editor if opened from there).
 *
 * Navigation state is the shared MenuState_t (menu_state.h).
 */

#ifndef APP_UI_VARS_H
#define APP_UI_VARS_H

#include "app_common.h"
#include "lvgl.h"

/*---------------------------------------------------------------------------
 * Screen show/hide API (caller holds Platform_LvglLock)
 *---------------------------------------------------------------------------*/
void Vars_ShowScreen(void);
void Vars_HideScreen(void);

/*---------------------------------------------------------------------------
 * Public API
 *---------------------------------------------------------------------------*/

/** Initialises VARS menu state and shows the screen. Called under Platform_LvglLock(). */
/* From Ui_MenuOpen() only, which holds Platform_LvglLock(). */
void Vars_MenuOpen(CalcMode_t return_to);

/** Resets VARS menu state and returns the saved return mode. Called from Ui_MenuClose(). */
CalcMode_t Vars_MenuClose(void);

/** Creates the VARS menu screen (hidden at start). */
void Vars_Init(void);

/** Redraws the VARS menu display from current state. */
void Vars_UpdateDisplay(void);

/** Token handler for MODE_VARS_MENU.  Returns true to consume token. */
bool Vars_HandleKey(Token_t t);

#endif /* APP_UI_VARS_H */
