/**
 * @file    ui_draw.h
 * @brief   DRAW menu UI — initialization, display-update, and token handler
 *          declarations.
 *
 * The DRAW menu is a single-list (no tabs) 7-item menu opened by 2nd+PRGM.
 * Items 2–7 insert their function token string into the expression buffer;
 * item 1 (ClrDraw) executes immediately.
 */

#ifndef APP_UI_DRAW_H
#define APP_UI_DRAW_H

#include "app_common.h"
#include "calc_engine.h"   /* CalcError_t */
#include "lvgl.h"

/*---------------------------------------------------------------------------
 * Screen show/hide API (caller holds Platform_LvglLock)
 *---------------------------------------------------------------------------*/
void Draw_ShowScreen(void);
void Draw_HideScreen(void);

/*---------------------------------------------------------------------------
 * Public API
 *---------------------------------------------------------------------------*/

/** Initialises DRAW menu state and shows the screen. Called under Platform_LvglLock(). */
void Draw_MenuOpen(CalcMode_t return_to);

/** Resets DRAW menu state and returns the saved return mode. Called from Ui_MenuClose(). */
CalcMode_t Draw_MenuClose(void);

/** Creates the DRAW menu screen (hidden at start). */
void Draw_Init(void);

/** Token handler for MODE_DRAW_MENU.  Returns true to consume token. */
bool Draw_HandleKey(Token_t t);

/**
 * @brief Try to execute @p line as a DRAW command (p. 5-2).
 *
 * Called on ENTER from the Home screen (history_enter_evaluate() in
 * calculator_core.c) and for each program line (ui_prgm.c's output adapter).
 * Returns true if @p line was a DRAW command (Line(, PT-On(, PT-Off(, PT-Chg(,
 * DrawF, Shade(, ClrDraw), with @p err its error (p. B-4) or CALC_OK: the
 * wrong number of arguments is ERROR 06 SYNTAX, an argument that fails gives
 * its own error, a Shade( resolution outside 1 to 8 is ERROR 16 INVALID, and
 * nothing is drawn. On the Home screen the caller then shows "Done" or the
 * error. Returns false if it is not one (the caller evaluates it).
 */
bool Draw_TryExecute(const char *line, CalcError_t *err);

#endif /* APP_UI_DRAW_H */
