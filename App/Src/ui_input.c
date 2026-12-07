/**
 * @file    ui_input.c
 * @brief   Home-screen key handling: typing an expression (Input_HandleKey).
 *
 * Part of the UI super-module.
 *
 * A store is part of the expression ("2->A"): STO inserts the arrow and
 * ENTER runs it (calc_store.c), as on the TI-81 (guidebook p. 1-20).
 *
 * Stays in calculator_core.c (uses private statics):
 *   Calc_HandleHistoryKey, commit_history_entry, history_enter_evaluate,
 *   history_load_offset, Draw_TryExecute.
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
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>

/* Operators that need a left operand start from ANS on an empty line
 * (guidebook p. 1-11). */
static bool needs_left_operand(Token_t t)
{
    switch (t) {
    case TOKEN_ADD:
    case TOKEN_SUB:
    case TOKEN_MULT:
    case TOKEN_DIV:
    case TOKEN_SQUARE:
    case TOKEN_X_INV:
    case TOKEN_POWER: return true;
    default: return false;
    }
}

/*---------------------------------------------------------------------------
 * Home-screen keys that are not editing
 *---------------------------------------------------------------------------*/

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
    Ui_UpdateCalculatorDisplay();
}

/* STO copies the arrow into the expression ("Ans→" on a blank line) and
 * sets the keyboard for a letter, the variable's name (guidebook p. 1-20). */
static void handle_sto_key(void)
{
    ExprEditor_PrependAns();
    ExprEditor_Insert(CALC_STORE_ARROW);
    Calc_SetReturnMode(Calc_GetMode());
    Calc_SetMode(MODE_ALPHA);
    Ui_UpdateCalculatorDisplay();
    Platform_LvglLock();
    Ui_UpdateStatusBar();
    Platform_LvglUnlock();
}

static void handle_normal_graph_nav(Token_t t)
{
    switch (t) {
    case TOKEN_Y_EQUALS:
        Ui_NavTo(Graph_GetState()->param_mode ? MODE_GRAPH_PARAM_YEQ : MODE_GRAPH_YEQ);
        break;
    case TOKEN_RANGE: Ui_NavTo(MODE_GRAPH_RANGE); break;
    case TOKEN_ZOOM: Ui_NavTo(MODE_GRAPH_ZOOM); break;
    case TOKEN_GRAPH: Ui_NavTo(MODE_GRAPH_FREE_CURSOR); break;
    case TOKEN_TRACE: Ui_NavTo(MODE_GRAPH_TRACE); break;
    default: break;
    }
}

/* A graph that a Home instruction or a program put on the screen (DRAW,
 * STAT DRAW, DispGraph) is over the Home screen. The next key leaves it:
 * the arrow keys move the free cursor on it; CLEAR and ENTER only go back
 * to the Home screen (as 2nd QUIT does, p. 5-3); any other key goes back
 * and then does what it does there, so typing is never hidden under the
 * graph. Returns true when the key has been used up. */
static bool leave_home_graph(Token_t t)
{
    switch (t) {
    case TOKEN_LEFT:
    case TOKEN_RIGHT:
    case TOKEN_UP:
    case TOKEN_DOWN:
        Ui_NavTo(MODE_GRAPH_FREE_CURSOR);
        Graph_HandleKey(t);
        return true;
    case TOKEN_Y_EQUALS:
    case TOKEN_RANGE:
    case TOKEN_ZOOM:
    case TOKEN_GRAPH:
    case TOKEN_TRACE: return false;   /* their own screens, as usual */
    default: break;
    }
    Platform_LvglLock();
    Ui_HideAllScreens();
    Platform_LvglUnlock();
    Ui_UpdateCalculatorDisplay();
    return t == TOKEN_CLEAR || t == TOKEN_ENTER;
}

/*---------------------------------------------------------------------------
 * Normal-mode main dispatcher
 *---------------------------------------------------------------------------*/

void Input_HandleKey(Token_t t)
{
    if (Graph_IsVisible() && leave_home_graph(t)) return;
    switch (t) {
    case TOKEN_LEFT:
    case TOKEN_RIGHT:
    case TOKEN_UP:
    case TOKEN_DOWN:
    case TOKEN_ENTER:
    case TOKEN_ENTRY: Calc_HandleHistoryKey(t); return;
    case TOKEN_CLEAR: handle_clear_key(); return;
    case TOKEN_MODE: UiMode_Open(); return;
    case TOKEN_MATH:
    case TOKEN_TEST:
    case TOKEN_MATRX:
    case TOKEN_PRGM:
    case TOKEN_STAT:
    case TOKEN_DRAW:
    case TOKEN_VARS: Ui_MenuOpen(t, Calc_GetMode()); return;
    case TOKEN_Y_VARS: Ui_MenuOpen(TOKEN_Y_VARS, Calc_GetMode()); return;
    case TOKEN_STO: handle_sto_key(); return;
    case TOKEN_Y_EQUALS:
    case TOKEN_RANGE:
    case TOKEN_ZOOM:
    case TOKEN_GRAPH:
    case TOKEN_TRACE: handle_normal_graph_nav(t); return;
    default: break;
    }

    /* Typing, DEL and INS: the shared line editor. X|T types T in
     * parametric mode (p. 1-21). */
    const LineEditOptions_t opt = {
        .text = LE_TEXT_ANY,
        .x_t  = Graph_GetState()->param_mode ? "T" : "X",
    };
    if (needs_left_operand(t)) ExprEditor_PrependAns();
    if (ExprEditor_HandleKey(t, &opt) != LE_IGNORED) Ui_UpdateCalculatorDisplay();
}
