/**
 * @file    ui_input.c
 * @brief   Normal-mode expression input handlers extracted from calculator_core.c.
 *
 * Part of the UI super-module.
 *
 * Functions moved here from calculator_core.c:
 *   expr_prepend_ans_if_empty, expr_insert_char, expr_insert_str,
 *   expr_delete_at_cursor, handle_digit_key, handle_arithmetic_op,
 *   handle_function_insert, handle_sto_key,
 *   handle_clear_key, handle_normal_graph_nav, handle_normal_mode.
 *
 * A store is part of the expression ("2->A"): STO inserts the arrow and
 * ENTER runs it (calc_store.c), as on the TI-81 (guidebook p. 1-20).
 *
 * Stays in calculator_core.c (uses private statics):
 *   handle_history_nav, commit_history_entry, history_enter_evaluate,
 *   history_load_offset, try_execute_draw_command.
 */

#include "ui_shared.h"
#include "calculator_core.h"
#include "expr_editor.h"
#include "calc_history.h"
#include "calc_engine.h"
#include "ui_mode.h"
#include "graph.h"
#include "expr_util.h"
#include "key_text.h"
#include "calc_store.h"
#include "ui_yvars.h"
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>

/*---------------------------------------------------------------------------
 * Forward declarations (static helpers)
 *---------------------------------------------------------------------------*/

static void expr_prepend_ans_if_empty(void);
static void expr_insert_char(char c);
void expr_insert_str(const char *s);
static void handle_digit_key(Token_t t);
static void handle_arithmetic_op(Token_t t);
static void handle_function_insert(Token_t t);
static void handle_sto_key(void);
static void handle_clear_key(void);
static void handle_normal_graph_nav(Token_t t);

/*---------------------------------------------------------------------------
 * Expression buffer helpers
 *---------------------------------------------------------------------------*/

static void expr_prepend_ans_if_empty(void)
{
    ExprEditor_PrependAns();
}

/**
 * @brief Inserts or overwrites a single character at cursor_pos.
 *
 * In overwrite mode (insert_mode == false) and cursor not at end, replaces
 * the character at cursor_pos and advances.  In insert mode, or at end,
 * characters shift right.
 */
static void expr_insert_char(char c)
{
    ExprEditor_InsertChar(c, Calc_GetInsertMode());
}

/**
 * @brief Inserts a string at cursor and advances the cursor by its length.
 *        Thin wrapper kept for callers in calculator_core.c and other UI files.
 */
void expr_insert_str(const char *s)
{
    ExprEditor_Insert(s);
}

/* Key text: a single character follows the insert/overwrite mode like a
 * typed digit; longer text (function names) is always inserted. */
static void expr_insert_key_text(const char *text)
{
    if (text == NULL) return;
    if (text[0] != '\0' && text[1] == '\0') expr_insert_char(text[0]);
    else                                     expr_insert_str(text);
}

/**
 * @brief Deletes the character immediately before cursor (backspace).
 *        Thin wrapper kept for callers in ui_prgm.c and prgm_editor.c.
 */
void expr_delete_at_cursor(void)
{
    ExprEditor_Delete();
}

/*---------------------------------------------------------------------------
 * Digit and operator key handlers
 *---------------------------------------------------------------------------*/

static void handle_digit_key(Token_t t)
{
    if (t == TOKEN_DECIMAL) {
        expr_insert_char('.');
    } else {
        expr_insert_char((char)((t - TOKEN_0) + '0'));
    }
    Update_Calculator_Display();
}

static void handle_arithmetic_op(Token_t t)
{
    switch (t) {
    /* Operators that need a left operand start from ANS on an empty line */
    case TOKEN_ADD: case TOKEN_SUB: case TOKEN_MULT: case TOKEN_DIV:
    case TOKEN_SQUARE: case TOKEN_X_INV: case TOKEN_POWER:
        expr_prepend_ans_if_empty();
        break;
    default: break;
    }
    expr_insert_key_text(KeyText_Insert(t));
    Update_Calculator_Display();
}

/*---------------------------------------------------------------------------
 * Normal-mode sub-handlers
 *---------------------------------------------------------------------------*/

static void handle_function_insert(Token_t t)
{
    expr_insert_key_text(KeyText_Insert(t));
    Update_Calculator_Display();
}

static void handle_clear_key(void)
{
    if (Graph_GetState()->active) {
        Platform_LvglLock();
        Graph_SetVisible(false);
        Platform_LvglUnlock();
        return;
    }
    /* CLEAR on the Home screen clears everything on it (guidebook p. 1-24). */
    ExprEditor_Clear();
    CalcHistory_ClearScreen();
    Update_Calculator_Display();
}

/* STO copies the arrow into the expression ("ANS->" on a blank line) and
 * sets the keyboard for a letter, the variable's name (guidebook p. 1-20). */
static void handle_sto_key(void)
{
    expr_prepend_ans_if_empty();
    expr_insert_str(CALC_STORE_ARROW);
    Calc_SetReturnMode(Calc_GetMode());
    Calc_SetMode(MODE_ALPHA);
    Update_Calculator_Display();
    Platform_LvglLock();
    ui_update_status_bar();
    Platform_LvglUnlock();
}

/* Y-VARS right after the arrow stores the expression's text in a Y= slot,
 * chosen from the menu; otherwise the menu inserts a Y name. */
static void handle_yvars_key(void)
{
    const char *buf   = ExprEditor_GetBuf();
    const char *arrow = CalcStore_Find(buf);
    if (arrow != NULL && arrow[2] == '\0' && arrow > buf) {
        char text[MAX_EXPR_LEN];
        snprintf(text, sizeof(text), "%.*s", (int)(arrow - buf), buf);
        ExprEditor_Clear();
        Platform_LvglLock();
        Yvars_OpenForSto(text);
        Platform_LvglUnlock();
        return;
    }
    menu_open(TOKEN_Y_VARS, Calc_GetMode());
}

static void handle_normal_graph_nav(Token_t t)
{
    switch (t) {
    case TOKEN_Y_EQUALS:
        nav_to(Graph_GetState()->param_mode ? MODE_GRAPH_PARAM_YEQ : MODE_GRAPH_YEQ);
        break;
    case TOKEN_RANGE: nav_to(MODE_GRAPH_RANGE); break;
    case TOKEN_ZOOM:  nav_to(MODE_GRAPH_ZOOM);  break;
    case TOKEN_GRAPH: nav_to(MODE_GRAPH_FREE_CURSOR); break;
    case TOKEN_TRACE: nav_to(MODE_GRAPH_TRACE); break;
    default:          break;
    }
}

/*---------------------------------------------------------------------------
 * Normal-mode main dispatcher
 *---------------------------------------------------------------------------*/

void handle_normal_mode(Token_t t)
{
    switch (t) {
    case TOKEN_0 ... TOKEN_9:
    case TOKEN_DECIMAL:
        handle_digit_key(t);        break;
    case TOKEN_ADD: case TOKEN_SUB: case TOKEN_MULT: case TOKEN_DIV:
    case TOKEN_SQUARE: case TOKEN_X_INV: case TOKEN_POWER:
    case TOKEN_L_PAR: case TOKEN_R_PAR: case TOKEN_NEG:
        handle_arithmetic_op(t);    break;
    case TOKEN_LEFT: case TOKEN_RIGHT:
    case TOKEN_UP:   case TOKEN_DOWN:
    case TOKEN_ENTER: case TOKEN_ENTRY:
        handle_history_nav(t);      break;
    case TOKEN_CLEAR:               handle_clear_key();          break;
    case TOKEN_DEL:                 expr_delete_at_cursor();
                                    Update_Calculator_Display(); break;
    case TOKEN_INS:                 Calc_SetInsertMode(!Calc_GetInsertMode());
                                    Update_Calculator_Display(); break;
    case TOKEN_MODE:                ui_mode_open();              break;
    case TOKEN_MATH:                menu_open(TOKEN_MATH,  Calc_GetMode()); break;
    case TOKEN_TEST:                menu_open(TOKEN_TEST,  Calc_GetMode()); break;
    case TOKEN_MATRX:               menu_open(TOKEN_MATRX, Calc_GetMode()); break;
    case TOKEN_PRGM:                menu_open(TOKEN_PRGM,  Calc_GetMode()); break;
    case TOKEN_STAT:                menu_open(TOKEN_STAT,  Calc_GetMode()); break;
    case TOKEN_DRAW:                menu_open(TOKEN_DRAW,  Calc_GetMode()); break;
    case TOKEN_VARS:                menu_open(TOKEN_VARS,   Calc_GetMode()); break;
    case TOKEN_Y_VARS:              handle_yvars_key();          break;
    case TOKEN_MTRX_A: case TOKEN_MTRX_B: case TOKEN_MTRX_C:
    case TOKEN_LIST_X: case TOKEN_LIST_Y:
    case TOKEN_SIN: case TOKEN_COS: case TOKEN_TAN:
    case TOKEN_ASIN: case TOKEN_ACOS: case TOKEN_ATAN:
    case TOKEN_ABS: case TOKEN_LN: case TOKEN_LOG: case TOKEN_SQRT:
    case TOKEN_EE: case TOKEN_E_X: case TOKEN_TEN_X:
    case TOKEN_PI: case TOKEN_ANS: case TOKEN_THETA:
    case TOKEN_SPACE: case TOKEN_COMMA: case TOKEN_QUOTES: case TOKEN_QSTN_M:
    case TOKEN_A: case TOKEN_B: case TOKEN_C: case TOKEN_D: case TOKEN_E:
    case TOKEN_F: case TOKEN_G: case TOKEN_H: case TOKEN_I: case TOKEN_J:
    case TOKEN_K: case TOKEN_L: case TOKEN_M: case TOKEN_N: case TOKEN_O:
    case TOKEN_P: case TOKEN_Q: case TOKEN_R: case TOKEN_S: case TOKEN_T:
    case TOKEN_U: case TOKEN_V: case TOKEN_W: case TOKEN_X: case TOKEN_Y:
    case TOKEN_Z:
        handle_function_insert(t);  break;
    case TOKEN_STO:                 handle_sto_key();            break;
    case TOKEN_X_T:
        /* In param mode insert T; in function mode insert X */
        handle_function_insert(Graph_GetState()->param_mode ? TOKEN_T : TOKEN_X);
        break;
    case TOKEN_Y_EQUALS: case TOKEN_RANGE: case TOKEN_ZOOM:
    case TOKEN_GRAPH:    case TOKEN_TRACE:
        handle_normal_graph_nav(t); break;
    default:                        break;
    }
}
