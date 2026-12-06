/**
 * @file    expr_editor.c
 * @brief   Main expression editor — owns the expression buffer, STO-pending flag,
 *          and main-screen cursor objects.
 *
 * State owned here:
 *   expr          — the live expression buffer (text + length + cursor position)
 *   cursor_visible — shared blink state toggled by the cursor timer
 *   cursor_box / cursor_inner — LVGL objects for the main-screen block cursor
 */

#include "ui_shared.h"   /* Ui_RenderCursor, Ui_CreateCursorBox, Platform_LvglLock/unlock */
#include "expr_util.h"
#include "expr_editor.h"
#include "line_edit.h"
#include "calculator_core.h"   /* Calc_GetInsertMode */
#include <string.h>

/*---------------------------------------------------------------------------
 * State
 *---------------------------------------------------------------------------*/

static char       expr_buf[MAX_EXPR_LEN];
static LineEdit_t expr           = {expr_buf, MAX_EXPR_LEN, 0, 0};
static bool       cursor_visible = true;
static lv_obj_t  *cursor_box     = NULL;
static lv_obj_t  *cursor_inner   = NULL;

/*---------------------------------------------------------------------------
 * Lifecycle
 *---------------------------------------------------------------------------*/

void ExprEditor_Init(lv_obj_t *parent)
{
    Ui_CreateCursorBox(parent, false, &cursor_box, &cursor_inner);
}

/*---------------------------------------------------------------------------
 * Buffer read access
 *---------------------------------------------------------------------------*/

const char *ExprEditor_GetBuf(void) { return expr.buf; }
int         ExprEditor_GetLen(void) { return (int)expr.len; }
int         ExprEditor_GetCursor(void) { return (int)expr.cursor; }
void        ExprEditor_SetCursor(int pos) { expr.cursor = (uint8_t)pos; }

/*---------------------------------------------------------------------------
 * STO-pending flag
 *---------------------------------------------------------------------------*/


/*---------------------------------------------------------------------------
 * Cursor blink state
 *---------------------------------------------------------------------------*/

bool ExprEditor_GetCursorVisible(void) { return cursor_visible; }
void ExprEditor_SetCursorVisible(bool v) { cursor_visible = v; }

/*---------------------------------------------------------------------------
 * Cursor rendering
 *---------------------------------------------------------------------------*/

/** Render cursor_box onto row_label at char_pos. */
void ExprEditor_CursorUpdate(lv_obj_t *row_label, uint32_t char_pos,
                             CalcMode_t mode, bool insert_mode)
{
    Ui_RenderCursor(cursor_box, cursor_inner, row_label, char_pos,
                    cursor_visible, mode, insert_mode);
}

void ExprEditor_CursorHide(void)
{
    if (cursor_box != NULL)
        lv_obj_add_flag(cursor_box, LV_OBJ_FLAG_HIDDEN);
}

/*---------------------------------------------------------------------------
 * Expression buffer mutations
 *---------------------------------------------------------------------------*/

LineEditResult_t ExprEditor_HandleKey(Token_t t, const LineEditOptions_t *opt)
{
    bool             ins = Calc_GetInsertMode();
    LineEditResult_t r   = LineEdit_HandleKey(&expr, t, opt, &ins);
    if (ins != Calc_GetInsertMode()) Calc_SetInsertMode(ins);
    return r;
}

void ExprEditor_Insert(const char *s)
{
    LineEdit_Insert(&expr, s);
}

void ExprEditor_Delete(void)
{
    LineEdit_Delete(&expr);
}

void ExprEditor_Clear(void)
{
    LineEdit_Clear(&expr);
}

void ExprEditor_Left(void)
{
    LineEdit_Left(&expr);
}

void ExprEditor_Right(void)
{
    LineEdit_Right(&expr);
}

void ExprEditor_PrependAns(void)
{
    ExprUtil_PrependAns(expr.buf, &expr.len, &expr.cursor, MAX_EXPR_LEN);
}

void ExprEditor_Reset(void)
{
    LineEdit_Clear(&expr);
}

void ExprEditor_LoadStr(const char *s)
{
    size_t len = strlen(s);
    if (len >= MAX_EXPR_LEN) len = MAX_EXPR_LEN - 1;
    memcpy(expr_buf, s, len);
    expr_buf[len] = '\0';
    LineEdit_Attach(&expr, expr_buf, MAX_EXPR_LEN);
}
