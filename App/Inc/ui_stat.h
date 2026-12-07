/**
 * @file    ui_stat.h
 * @brief   STAT menu, DATA editor and results screen UI — initialization,
 *          display-update, and token handler declarations.
 */

#ifndef APP_UI_STAT_H
#define APP_UI_STAT_H

#include "app_common.h"
#include "lvgl.h"
#include "menu_state.h"
#include "calc_engine.h"

/* StatMenuState_t replaced by shared MenuState_t. */

/*---------------------------------------------------------------------------
 * Stat data / results accessors
 *---------------------------------------------------------------------------*/

/** Returns a read-only pointer to the current stat data list. */
const StatData_t *Stat_GetData(void);

/** Returns a read-only pointer to the last computed stat results. */
const StatResults_t *Stat_GetResults(void);

/** Overwrites the stat data list from *src (used by persist restore). */
void Stat_SetData(const StatData_t *src);

/** Writes value to list_x[index-1] (1-based).  No-op if index out of range. */
void Stat_WriteListX(uint8_t index, double value);

/** Writes value to list_y[index-1] (1-based).  No-op if index out of range. */
void Stat_WriteListY(uint8_t index, double value);

/*---------------------------------------------------------------------------
 * Screen show/hide API (caller holds Platform_LvglLock)
 *---------------------------------------------------------------------------*/
void Stat_ShowMenuScreen(void);
void Stat_HideMenuScreen(void);
void Stat_ShowEditScreen(void);
void Stat_HideEditScreen(void);
void Stat_ShowResultsScreen(void);
void Stat_HideResultsScreen(void);

/*---------------------------------------------------------------------------
 * Public API
 *---------------------------------------------------------------------------*/

/** Creates the STAT tab-menu screen (hidden at start). */
void Stat_Init(void);

/** Creates the DATA list-editor screen (hidden at start). */
void Stat_InitEdit(void);

/** Creates the results readout screen (hidden at start). */
void Stat_InitResults(void);

/** Redraws the STAT tab-menu display from current state. */
void Stat_UpdateDisplay(void);

/** Redraws the DATA editor display from current state. */
void Stat_UpdateEditDisplay(void);

/** Places the DATA editor's cursor (also called by the cursor blink timer). */
void Stat_UpdateEditCursor(void);

/** True while the DATA editor's screen is shown. */
bool Stat_IsEditScreenVisible(void);

/** Redraws the results display from stat_results. */
void Stat_UpdateResultsDisplay(void);

/** The results screen's text, one "name=value" per line (for tests). */
const char *Stat_GetResultsText(void);

/** Resets DATA editor state and transitions to MODE_STAT_EDIT. */
void Stat_EditOpen(void);

/** Initialises STAT menu state and shows the screen. Called under Platform_LvglLock(). */
void Stat_MenuOpen(CalcMode_t return_to);

/** Resets STAT menu state and returns the saved return mode. Called from Ui_MenuClose(). */
CalcMode_t Stat_MenuClose(void);

/** Token handler for MODE_STAT_MENU.
 *  Consumes: TOKEN_UP/DOWN (tab navigation), TOKEN_ENTER (open selected item),
 *  TOKEN_CLEAR / TOKEN_2ND_QUIT (close menu, return to return_mode).
 *  Returns true to consume token, false to let the caller handle it. */
bool Stat_HandleKey(Token_t t);

/** Token handler for MODE_STAT_EDIT (DATA list editor, p. 7-4, 7-5).
 *  On a value: the shared line editor's keys (digits, '.', (-), LEFT/RIGHT
 *  over the digits, DEL, INS, CLEAR); LEFT from the first digit goes onto
 *  the value's = sign; ENTER/DOWN and UP store the value and move X → Y →
 *  next point and back; CLEAR on an empty value returns to the STAT menu.
 *  On the = sign: INS inserts a point, DEL deletes it, RIGHT returns to the
 *  value, UP/DOWN move between points.
 *  Returns true to consume token. */
bool Stat_HandleEditKey(Token_t t);

/** Token handler for MODE_STAT_RESULTS: any key returns to the Home screen.
 *  Always returns true (consumed). */
bool Stat_HandleResultsKey(Token_t t);

/**
 * @brief Run @p line if it is a STAT instruction (1-Var, LinReg, LnReg,
 *        ExpReg, PwrReg, Hist, Scatter, xyLine, ClrStat, xSort, ySort; p. 7-2).
 *
 * A calculation shows the results screen (from the Home screen it takes the
 * keys, MODE_STAT_RESULTS); a plot draws on the graph. @p err is the error
 * that stopped it (a calculation: ERROR 18, 02 or 04, calc_stat.h; Hist:
 * ERROR 16), else CALC_OK.
 * @return false if @p line is not a STAT instruction.
 */
bool Stat_TryExecute(const char *line, CalcError_t *err);

#endif /* APP_UI_STAT_H */
