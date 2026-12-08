/**
 * @file  calculator_core.c
 * @brief Pure calculator state: mode, ANS, angle, insert-mode, and history.
 *
 * Remaining responsibilities after extraction:
 *   1. Pure state variables (current_mode, return_mode,
 *      insert_mode) and their getter/setter API.
 *   2. LVGL mutex helpers (Platform_LvglLock / Platform_LvglUnlock).
 *   3. History evaluation and navigation (commit_history_entry,
 *      history_enter_evaluate, Calc_HandleHistoryKey).
 *
 * Extracted responsibilities:
 *   - LVGL UI object creation and display rendering → ui_main_display.c
 *   - Token dispatch table and FreeRTOS task → mode_dispatcher.c
 *   - Expression buffer state → expr_editor.c
 *   - History ring-buffer state → calc_history.c
 */

#include "app_common.h"
#include "calc_engine.h"
#include "graph.h"
#include "graph_draw.h"
#include "persist.h"
#include "prgm_exec.h"
#include "ui_shared.h"
#include "calc_history.h"
#include "calc_store.h"
#include "calculator_core.h"
#include "ui_mode.h"
#include "ui_input.h"
#include "ui_math_menu.h"
#include "ui_matrix.h"
#include "ui_prgm.h"
#include "prgm_editor.h"
#include "ui_prgm_ctl.h"
#include "ui_prgm_io.h"
#include "ui_prgm_exec.h"
#include "ui_prgm_mode.h"
#include "ui_stat.h"
#include "ui_draw.h"
#include "ui_vars.h"
#include "ui_yvars.h"
#include "ui_reset.h"
#include "ui_error.h"
#include "ui_busy.h"
#include "graph_ui.h"
#include "graph_ui_range.h"
#include "ui_graph_zoom.h"
#include "ui_palette.h"
#include "expr_util.h"
#include "expr_editor.h"
#include "lvgl.h"
#include "calc_mode_topology.h"
#include "ui_main_display.h"
#include "calc_state.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*---------------------------------------------------------------------------
 * Private variables
 *---------------------------------------------------------------------------*/

static bool insert_mode = false;

static CalcMode_t current_mode = MODE_NORMAL;
static CalcMode_t return_mode  = MODE_NORMAL;
/*---------------------------------------------------------------------------
 * Mode getter/setter API (declared in calculator_core.h)
 *---------------------------------------------------------------------------*/

void Calc_SetMode(CalcMode_t mode)
{
#ifndef NDEBUG
    assert(CalcMode_IsValidTransition(mode));
#endif
    current_mode = mode;
}
void        Calc_SetReturnMode(CalcMode_t mode) { return_mode = mode; }
CalcMode_t  Calc_GetMode(void) { return current_mode; }
CalcMode_t  Calc_GetReturnMode(void) { return return_mode; }
const char *Calc_GetExprBuf(void) { return ExprEditor_GetBuf(); }
void        Calc_ResetInputState(void) { ExprEditor_Reset(); }

/*---------------------------------------------------------------------------
 * Expression editor state getter/setter API (declared in calculator_core.h)
 *---------------------------------------------------------------------------*/

bool Calc_GetInsertMode(void) { return insert_mode; }
void Calc_SetInsertMode(bool v) { insert_mode = v; }

LineEditResult_t Calc_EditKey(LineEdit_t *le, Token_t t, const LineEditOptions_t *opt)
{
    return LineEdit_HandleKey(le, t, opt, &insert_mode);
}
bool Calc_GetCursorVisible(void) { return ExprEditor_GetCursorVisible(); }
void Calc_SetCursorVisible(bool v) { ExprEditor_SetCursorVisible(v); }

/*---------------------------------------------------------------------------
 * Forward declarations for helpers defined later in this file
 *---------------------------------------------------------------------------*/

static void history_load_offset(uint8_t offset);
static void history_enter_evaluate(void);
void        Calc_HandleHistoryKey(Token_t t);  /* non-static: called from ui_input.c */

/*---------------------------------------------------------------------------
 * History commit helpers
 *---------------------------------------------------------------------------*/

/**
 * @brief Write a completed evaluation into the next history slot and refresh the display.
 *
 * Calls UiDisplay_PushMatrixToRing when the result contains a matrix, then
 * commits to the history ring buffer and triggers a UI refresh.
 */
static void commit_history_entry(const char *expr_buf, const char *result_str,
                                 const CalcResult_t *r)
{
    uint8_t ring_idx = 0, ring_gen = 0, rows_cache = 0;
    if (r->has_matrix) {
        UiDisplay_PushMatrixToRing((uint8_t)r->matrix_idx,
                                   &ring_idx, &ring_gen, &rows_cache);
    }
    CalcHistory_Commit(expr_buf, result_str, r->has_matrix, ring_idx, ring_gen, rows_cache);
    Platform_LvglLock();
    CalcHistory_UpdateDisplay();
    Platform_LvglUnlock();
}

/* The expression entered @p offset entries back (1 = the last), or NULL when
 * there is none. A program's Disp output and rows with no expression ("Done",
 * "Mem cleared") are not entries: ENTER and ENTRY skip them, so after a
 * program has run they replay its call, Prgm1 (p. 1-26, 9-13). */
static const char *entry_at(uint8_t offset)
{
    if (offset == 0 || offset > HISTORY_RECALL_DEPTH) return NULL;
    uint32_t count = CalcHistory_GetCount();
    uint32_t back  = count < HISTORY_LINE_COUNT ? count : HISTORY_LINE_COUNT;
    for (uint32_t i = 1; i <= back; i++) {
        const HistoryEntry_t *h = CalcHistory_GetEntry((uint8_t)((count - i) % HISTORY_LINE_COUNT));
        if (!h->output && h->expression[0] != '\0' && --offset == 0) return h->expression;
    }
    return NULL;
}

const char *Calc_LastEntry(void) { return entry_at(1); }

/* Load a history entry at the given scroll offset into the expression buffer. */
static void history_load_offset(uint8_t offset)
{
    const char *e = entry_at(offset);
    ExprEditor_LoadStr(e != NULL ? e : "");
    Ui_UpdateCalculatorDisplay();
}

bool Calc_TryInstruction(const char *line, CalcError_t *err)
{
    *err = CALC_OK;
    if (Draw_TryExecute(line, err)) return true;
    if (Yvars_TryExecute(line, err)) return true;
    return Stat_TryExecute(line, err);
}

/* Evaluate (or run) the current expression on TOKEN_ENTER.
 * Called only when expr_len > 0. */
static void history_enter_evaluate(void)
{
    const char *ebuf = ExprEditor_GetBuf();
    if (Prgm_IsCall(ebuf)) {
        int8_t slot = Prgm_CallTarget(ebuf);
        CalcHistory_Commit(ebuf, "", false, 0, 0, 0);
        ExprEditor_Clear();
        CalcHistory_ResetRecallOffset();
        Ui_UpdateCalculatorDisplay();
        if (slot >= 0)
            Prgm_RunStart((uint8_t)slot);
        return;
    }
    CalcError_t ierr;
    if (Calc_TryInstruction(ebuf, &ierr)) {
        if (ierr != CALC_OK) {
            Error_Open(ierr, ebuf, 0, true);
            ExprEditor_Clear();
            CalcHistory_ResetRecallOffset();
            return;
        }
        CalcHistory_Commit(ebuf, "Done", false, 0, 0, 0);
        ExprEditor_Clear();
        CalcHistory_ResetRecallOffset();
        Platform_LvglLock();
        CalcHistory_UpdateDisplay();
        Platform_LvglUnlock();
        Ui_UpdateCalculatorDisplay();
        return;
    }
    CalcResult_t result = CalcStore_Execute(CalcState_Get(), ebuf);   /* a store too: "2->A" */
    if (result.error != CALC_OK) {
        Error_Open(result.error, ebuf, result.error_offset, true);
        ExprEditor_Clear();
        CalcHistory_ResetRecallOffset();
        return;
    }
    char result_str[MAX_RESULT_LEN];
    UiDisplay_FormatResult(&result, result_str, MAX_RESULT_LEN);
    commit_history_entry(ebuf, result_str, &result);
    ExprEditor_Clear();
    CalcHistory_ResetRecallOffset();
    Ui_UpdateCalculatorDisplay();   /* the entry line is blank now, not the old expression */
}

void Calc_HandleHistoryKey(Token_t t)
{
    switch (t) {
    case TOKEN_LEFT: {
        int8_t focus = CalcHistory_GetMatrixScrollFocus();
        if (ExprEditor_GetLen() == 0 && focus >= 0 &&
            UiDisplay_GetHistoryMatrix(CalcHistory_GetEntry((uint8_t)focus)) != NULL) {
            uint8_t off = CalcHistory_GetMatrixScrollOffset();
            if (off > 0) {
                CalcHistory_SetMatrixScrollOffset(off - 1);
                Ui_UpdateCalculatorDisplay();
            }
        } else if (ExprEditor_GetCursor() > 0) {
            ExprEditor_Left();
            Ui_UpdateCalculatorDisplay();
        }
    } break;

    case TOKEN_RIGHT: {
        int8_t focus = CalcHistory_GetMatrixScrollFocus();
        if (ExprEditor_GetLen() == 0 && focus >= 0) {
            const CalcMatrix_t *m =
                UiDisplay_GetHistoryMatrix(CalcHistory_GetEntry((uint8_t)focus));
            if (m != NULL) {
                /* matrix_row_total_width computation: [ + cols*width + separators + ] */
                /* Re-derive total width inline using the same formula as ui_main_display.c */
                uint8_t widths[CALC_MATRIX_MAX_DIM] = {0};
                for (int r = 0; r < (int)m->rows; r++) {
                    for (int c = 0; c < (int)m->cols; c++) {
                        char cell[CALC_CELL_BUF];
                        Calc_FormatCell(CalcState_Get(), m->data[r][c], cell, sizeof(cell));
                        uint8_t len = (uint8_t)ExprUtil_Utf8ByteToGlyph(cell, (uint32_t)strlen(cell));
                        if (len > widths[c]) widths[c] = len;
                    }
                }
                int total_w = 2;
                for (int c = 0; c < (int)m->cols; c++) {
                    if (c > 0) total_w++;
                    total_w += widths[c];
                }
                int     cpr     = (int)UiDisplay_GetExprCharsPerRow();
                int     max_off = (total_w > cpr) ? (total_w - cpr) : 0;
                uint8_t off     = CalcHistory_GetMatrixScrollOffset();
                if ((int)off < max_off) {
                    CalcHistory_SetMatrixScrollOffset(off + 1);
                    Ui_UpdateCalculatorDisplay();
                }
            }
        } else if (ExprEditor_GetCursor() < ExprEditor_GetLen()) {
            ExprEditor_Right();
            Ui_UpdateCalculatorDisplay();
        }
    } break;

    case TOKEN_UP: {
        int8_t recall = CalcHistory_GetRecallOffset();
        if ((ExprEditor_GetLen() == 0 || recall > 0) &&
            entry_at((uint8_t)(recall + 1)) != NULL) {
            CalcHistory_RecallUp();
            history_load_offset((uint8_t)CalcHistory_GetRecallOffset());
        }
    } break;

    case TOKEN_DOWN: {
        int8_t recall = CalcHistory_GetRecallOffset();
        if (recall > 0) {
            CalcHistory_RecallDown();
            recall = CalcHistory_GetRecallOffset();
            if (recall == 0) {
                ExprEditor_Clear();
                Ui_UpdateCalculatorDisplay();
            } else {
                history_load_offset((uint8_t)recall);
            }
        }
    } break;

    case TOKEN_ENTER:
        /* ENTER on a blank line runs the last entry again (guidebook p. 1-23),
         * exactly as if it had been typed. */
        if (ExprEditor_GetLen() == 0) {
            const char *last = entry_at(1);
            if (last == NULL) break;
            ExprEditor_LoadStr(last);
        }
        Platform_LvglLock();
        Busy_Show();   /* while it calculates (p. 1-6) */
        Platform_LvglUnlock();
        history_enter_evaluate();
        Platform_LvglLock();
        Busy_Hide();
        Platform_LvglUnlock();
        break;

    case TOKEN_ENTRY:
        if (entry_at(1) != NULL) {
            CalcHistory_ResetRecallOffset();
            CalcHistory_RecallUp();
            history_load_offset(1);
        }
        break;

    default: break;
    }
}
