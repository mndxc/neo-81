/**
 * @file    calculator_core.h
 * @brief   Public API for calculator_core.c — mode routing, UI refresh,
 *          and insert/cursor state.
 *
 * ANS getter/setter and angle-mode accessor declarations have moved to
 * calc_engine.h (included below) so Application Core modules can access
 * them without depending on the UI Logic layer.
 */

#ifndef CALCULATOR_CORE_H
#define CALCULATOR_CORE_H

#include <stdbool.h>
#include <stdint.h>
#include "app_common.h"  /* CalcMode_t */
#include "calc_engine.h" /* CalcResult_t — needed for UiDisplay_FormatResult */
#include "line_edit.h"   /* LineEdit_t */

/* ANS, the angle mode and the other MODE settings live in the calculator's
 * CalcContext_t: see calc_state.h. */

/** Clear the expression being edited on the home screen. */

/*
 * Mode getter/setter API.
 *
 * Rules:
 *   - All mode transitions outside calculator_core.c must go through
 *     Calc_SetMode() / Calc_SetReturnMode().
 *   - These are plain setters — no business logic, no lock acquisition.
 *     Callers hold Platform_LvglLock() when needed, same as before.
 *
 * Modal lifecycle pattern (e.g. entering MATRIX_MENU from NORMAL):
 *   1. Calc_SetReturnMode(Calc_GetMode())  — save the mode to restore on exit
 *   2. Calc_SetMode(MODE_MATRIX_MENU)      — enter the overlay mode
 *   On exit (CLEAR / QUIT):
 *   3. Calc_SetMode(Calc_GetReturnMode())  — restore saved mode
 *
 * Calc_SetMode()       — use for immediate, unconditional mode changes.
 * Calc_SetReturnMode() — use to record which mode to restore when an overlay
 *                        (menu, editor) closes.  Never set this without also
 *                        calling Calc_SetMode() to enter the overlay.
 */
void       Calc_SetMode(CalcMode_t mode);
void       Calc_SetReturnMode(CalcMode_t mode);
CalcMode_t Calc_GetMode(void);
CalcMode_t Calc_GetReturnMode(void);

/*
 * Expression buffer read accessor — returns expr.buf as a const pointer.
 * Used by ui_draw.c to inspect the current expression.
 */
const char *Calc_GetExprBuf(void);

/*
 * Input state reset — clears the expression buffer. Used by ui_reset.c
 * after a full memory clear.
 */
void Calc_ResetInputState(void);

/*
 * Input-mode state getter/setter API.
 *
 * insert_mode and cursor_visible are shared across all overlay cursor editors
 * (Y=, RANGE, MATRIX, PRGM, etc.) and remain in calculator_core.c.
 * The expression buffer and the main-screen cursor are in expr_editor.h.
 */
bool Calc_GetInsertMode(void);
void Calc_SetInsertMode(bool v);
bool Calc_GetCursorVisible(void);
void Calc_SetCursorVisible(bool v);

/** One key in any editor's line (line_edit.h), with the calculator's one
 *  insert mode: INS in one editor holds in all of them. */
LineEditResult_t Calc_EditKey(LineEdit_t *le, Token_t t, const LineEditOptions_t *opt);

/*
 * Format a CalcResult_t into a display string and update ANS as a side-effect.
 * Called by ui_prgm.c and the main expression evaluation path in calculator_core.c.
 */
void UiDisplay_FormatResult(const CalcResult_t *r, char *buf, int buf_size);

/*
 * Super-module internal display/nav functions — defined in calculator_core.c,
 * called by other UI super-module files (graph_ui.c, ui_prgm.c, etc.).
 */
void UiDisplay_Refresh(void);
void UiDisplay_OutputRow(uint8_t row_1based, const char *text);
void Calc_HandleHistoryKey(Token_t t);

/** The Home screen's last entry (what 2nd ENTRY recalls, p. 1-23), or NULL
 *  if there is none. */
const char *Calc_LastEntry(void);

/**
 * @brief Run @p line if it is an instruction a menu outside the core owns:
 *        DRAW (p. 5-2), STAT (p. 7-2) or Y-VARS ON/OFF (p. 3-19).
 *
 * The Home screen runs these on ENTER, and a program for each of its lines
 * (ui_prgm.c's output adapter, guidebook p. 8-4). @p err is the error that
 * stopped it, else CALC_OK.
 * @return false if @p line is none of them (the caller evaluates it).
 */
bool Calc_TryInstruction(const char *line, CalcError_t *err);


#endif /* CALCULATOR_CORE_H */
