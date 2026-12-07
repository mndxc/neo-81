/**
 * @file    test_normal_mode.c
 * @brief   Host-compiled unit tests for Input_HandleKey() and its
 *          eight static sub-handlers in calculator_core.c.
 *
 * Build and run (no ARM toolchain required):
 *   cmake -S App/Tests -B build/tests && cmake --build build/tests
 *   ./build/tests/test_normal_mode
 *
 * Returns 0 on all pass, 1 on any failure.
 *
 * Testing strategy:
 *   - The whole calculator runs (ui_test.h); each test starts from RESET.
 *   - Call Input_HandleKey(TOKEN_*) directly, or press keys with
 *     UiTest_Press(), and read state through the modules' accessors
 *     (ExprEditor_*, Calc_GetMode, CalcHistory_*, CalcState_Get).
 *
 * Sub-handlers under test:
 *   handle_digit_key        — TOKEN_0..TOKEN_9, TOKEN_DECIMAL
 *   handle_arithmetic_op    — arithmetic/grouping operators
 *   handle_function_insert  — trig, math, alpha letter inserts
 *   Calc_HandleHistoryKey      — UP/DOWN/LEFT/RIGHT/ENTER/ENTRY
 *   handle_clear_key        — TOKEN_CLEAR
 *   handle_sto_key          — TOKEN_STO
 *   Input_HandleKey      — TOKEN_INS toggle, TOKEN_DEL, dispatch tokens
 */

#include "unity.h"
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "ui_test.h"
#include "ui_input.h"         /* Input_HandleKey */
#include "calculator_core.h"
#include "expr_editor.h"
#include "calc_history.h"
#include "calc_state.h"
#include "prgm_exec.h"
#include "graph.h"
#include "calc_store.h"

#define NEAR(a, b) (fabs((double)(a) - (double)(b)) < 1e-4)

/* -------------------------------------------------------------------------
 * Helpers
 * ---------------------------------------------------------------------- */

/** A fresh calculator (QUIT, RESET, CLEAR), in Degree mode with ANS = 0. */
static void reset_state(void)
{
    UiTest_Start();
    CalcState_Get()->degrees = true;
}

/** The newest history entry. */
static const HistoryEntry_t *newest_entry(void)
{
    return CalcHistory_GetEntry((uint8_t)((CalcHistory_GetCount() - 1u) % HISTORY_LINE_COUNT));
}

/** Put @p text in the expression buffer with the cursor at its end. */
static void load_expr(const char *text)
{
    ExprEditor_LoadStr(text);
    ExprEditor_SetCursor(ExprEditor_GetLen());
}

/* -------------------------------------------------------------------------
 * Group 1: handle_digit_key — expression buffer mutations (11 tests)
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - TOKEN_0..TOKEN_9 insert their ASCII character at cursor_pos; TOKEN_DECIMAL inserts '.'.
 *   - Digits do not auto-prepend ANS (only binary arithmetic operators do).
 *   - NOT tested: digit insertion in insert_mode, digit near MAX_EXPR_LEN boundary.       */
static void test_digit_key(void)
{
    /* 1. Single digit appended to empty expression */
    reset_state();
    Input_HandleKey(TOKEN_5);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetLen() == 1 && ExprEditor_GetBuf()[0] == '5', "digit: TOKEN_5 inserts '5'");

    /* 2. Multiple digits form a multi-char number */
    reset_state();
    Input_HandleKey(TOKEN_1);
    Input_HandleKey(TOKEN_2);
    Input_HandleKey(TOKEN_3);
    TEST_ASSERT_TRUE_MESSAGE(strcmp(ExprEditor_GetBuf(), "123") == 0, "digit: 1,2,3 → \"123\"");
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetCursor() == 3, "digit: cursor at end after three digits");

    /* 3. Decimal point inserts '.' */
    reset_state();
    Input_HandleKey(TOKEN_3);
    Input_HandleKey(TOKEN_DECIMAL);
    Input_HandleKey(TOKEN_1);
    TEST_ASSERT_TRUE_MESSAGE(strcmp(ExprEditor_GetBuf(), "3.1") == 0, "digit: decimal point inserts '.'");

    /* 4. TOKEN_0 inserts '0' */
    reset_state();
    Input_HandleKey(TOKEN_0);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetBuf()[0] == '0', "digit: TOKEN_0 inserts '0'");

    /* 5. TOKEN_9 inserts '9' */
    reset_state();
    Input_HandleKey(TOKEN_9);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetBuf()[0] == '9', "digit: TOKEN_9 inserts '9'");

    /* 6. All ten digit tokens produce correct characters */
    reset_state();
    Input_HandleKey(TOKEN_0);
    Input_HandleKey(TOKEN_1);
    Input_HandleKey(TOKEN_2);
    Input_HandleKey(TOKEN_3);
    Input_HandleKey(TOKEN_4);
    Input_HandleKey(TOKEN_5);
    Input_HandleKey(TOKEN_6);
    Input_HandleKey(TOKEN_7);
    Input_HandleKey(TOKEN_8);
    Input_HandleKey(TOKEN_9);
    TEST_ASSERT_TRUE_MESSAGE(strcmp(ExprEditor_GetBuf(), "0123456789") == 0, "digit: all ten tokens correct");

    /* 7. Digit does not auto-prepend ANS on empty expression */
    reset_state();
    CalcState_Get()->ans = 42.0;
    Input_HandleKey(TOKEN_7);
    TEST_ASSERT_TRUE_MESSAGE(strcmp(ExprEditor_GetBuf(), "7") == 0, "digit: no Ans prepend on digit");
}

/* -------------------------------------------------------------------------
 * Group 2: handle_arithmetic_op — ANS prepend + operator insertion (14 tests)
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - Binary operators (+, -, *, /, ^) on empty expression auto-prepend "ANS" then insert.
 *   - On a non-empty expression the operator is appended without any ANS prepend.
 *   - L_PAR and TOKEN_NEG never prepend ANS even on an empty expression.
 *   - SQUARE and X_INV are postfix — they append "^2" / "^-1" to existing content.
 *   - NOT tested: operators at MAX_EXPR_LEN boundary, operators in insert_mode.           */
static void test_arithmetic_op(void)
{
    /* 1. ADD on empty expression prepends ANS */
    reset_state();
    CalcState_Get()->ans = 5.0;
    Input_HandleKey(TOKEN_ADD);
    TEST_ASSERT_TRUE_MESSAGE(strncmp(ExprEditor_GetBuf(), "Ans", 3) == 0, "arith: ADD on empty prepends Ans");
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetBuf()[3] == '+', "arith: ADD inserts '+' after Ans");

    /* 2. SUB on empty expression prepends ANS */
    reset_state();
    CalcState_Get()->ans = 3.0;
    Input_HandleKey(TOKEN_SUB);
    TEST_ASSERT_TRUE_MESSAGE(strncmp(ExprEditor_GetBuf(), "Ans", 3) == 0, "arith: SUB on empty prepends Ans");
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetBuf()[3] == '-', "arith: SUB inserts '-' after Ans");

    /* 3. ADD on non-empty expression appends without prepending ANS */
    reset_state();
    load_expr("2");
    Input_HandleKey(TOKEN_ADD);
    TEST_ASSERT_TRUE_MESSAGE(strcmp(ExprEditor_GetBuf(), "2+") == 0, "arith: ADD appends '+' to existing expr");

    /* 4. MULT on empty prepends ANS */
    reset_state();
    Input_HandleKey(TOKEN_MULT);
    TEST_ASSERT_TRUE_MESSAGE(strncmp(ExprEditor_GetBuf(), "Ans", 3) == 0, "arith: MULT prepends Ans");
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetBuf()[3] == '*', "arith: MULT inserts '*'");

    /* 5. DIV on empty prepends ANS */
    reset_state();
    Input_HandleKey(TOKEN_DIV);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetBuf()[3] == '/', "arith: DIV inserts '/'");

    /* 6. POWER on empty prepends ANS */
    reset_state();
    Input_HandleKey(TOKEN_POWER);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetBuf()[3] == '^', "arith: POWER inserts '^'");

    /* 7. SQUARE inserts ² */
    reset_state();
    load_expr("X");
    Input_HandleKey(TOKEN_SQUARE);
    TEST_ASSERT_TRUE_MESSAGE(strcmp(ExprEditor_GetBuf(), "X" CALC_SYM_SQUARE) == 0, "arith: SQUARE appends ²");

    /* 8. X_INV inserts ⁻¹ */
    reset_state();
    load_expr("X");
    Input_HandleKey(TOKEN_X_INV);
    TEST_ASSERT_TRUE_MESSAGE(strcmp(ExprEditor_GetBuf(), "X" CALC_SYM_INV) == 0, "arith: X_INV appends ⁻¹");

    /* 9. L_PAR inserts '(' — no ANS prepend */
    reset_state();
    Input_HandleKey(TOKEN_L_PAR);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetBuf()[0] == '(' && strncmp(ExprEditor_GetBuf(), "Ans", 3) != 0,
                             "arith: L_PAR no Ans prepend");

    /* 10. R_PAR inserts ')' — no ANS prepend */
    reset_state();
    load_expr("(2");
    Input_HandleKey(TOKEN_R_PAR);
    TEST_ASSERT_TRUE_MESSAGE(strcmp(ExprEditor_GetBuf(), "(2)") == 0, "arith: R_PAR inserts ')'");

    /* 11. NEG inserts '-' without ANS prepend */
    reset_state();
    Input_HandleKey(TOKEN_NEG);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetBuf()[0] == '-' && strncmp(ExprEditor_GetBuf(), "Ans", 3) != 0,
                             "arith: NEG inserts '-' without Ans");

    /* 12. Cursor advances correctly after operator insert */
    reset_state();
    load_expr("3");
    Input_HandleKey(TOKEN_ADD);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetCursor() == 2, "arith: cursor at 2 after '3+'");
}

/* -------------------------------------------------------------------------
 * Group 3: handle_function_insert — insert strings (16 tests)
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - Function tokens insert their name without an opening '(' (guidebook p. 1-10).
 *   - Multi-byte UTF-8 tokens (TOKEN_SQRT=3B √, TOKEN_PI=2B π) insert correct byte sequences.
 *   - Cursor always advances to the end of the inserted string.
 *   - NOT tested: function insertion in insert_mode, insertion when expr is near MAX_EXPR_LEN. */
static void test_function_insert(void)
{
    /* Functions insert their name with no '(' (TI-81 style: "sin 45", "√5") */
    static const struct {
        Token_t     t;
        const char *text;
    } k_inserts[] = {
        {TOKEN_SIN, "sin "},
        {TOKEN_COS, "cos "},
        {TOKEN_TAN, "tan "},
        {TOKEN_LN, "ln "},
        {TOKEN_LOG, "log "},
        {TOKEN_ABS, "abs "},
        {TOKEN_E_X, "e^"},
        {TOKEN_TEN_X, CALC_SYM_TEN "^"},
        {TOKEN_ANS, "Ans"},
        {TOKEN_SQRT, "\xE2\x88\x9A"},
        {TOKEN_ASIN, "sin\xEE\x80\x81 "},
    };
    for (size_t k = 0; k < sizeof(k_inserts) / sizeof(k_inserts[0]); k++) {
        reset_state();
        Input_HandleKey(k_inserts[k].t);
        TEST_ASSERT_EQUAL_STRING(k_inserts[k].text, ExprEditor_GetBuf());
        TEST_ASSERT_EQUAL_INT(ExprEditor_GetLen(), ExprEditor_GetCursor());
    }

    /* 11. EE inserts its E */
    reset_state();
    Input_HandleKey(TOKEN_EE);
    TEST_ASSERT_TRUE_MESSAGE(strcmp(ExprEditor_GetBuf(), CALC_SYM_EE) == 0, "func: TOKEN_EE → E");

    /* 12. PI inserts the UTF-8 π character (2 bytes) */
    reset_state();
    Input_HandleKey(TOKEN_PI);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetLen() == 2, "func: TOKEN_PI inserts 2-byte UTF-8 π");
    TEST_ASSERT_TRUE_MESSAGE((uint8_t)ExprEditor_GetBuf()[0] == 0xCF && (uint8_t)ExprEditor_GetBuf()[1] == 0x80,
                             "func: TOKEN_PI UTF-8 bytes correct");

    /* 13. Alpha token TOKEN_A inserts 'A' */
    reset_state();
    Input_HandleKey(TOKEN_A);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetBuf()[0] == 'A' && ExprEditor_GetLen() == 1, "func: TOKEN_A → 'A'");

    /* 14. Alpha token TOKEN_Z inserts 'Z' */
    reset_state();
    Input_HandleKey(TOKEN_Z);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetBuf()[0] == 'Z' && ExprEditor_GetLen() == 1, "func: TOKEN_Z → 'Z'");

    /* 15. TOKEN_MTRX_A inserts "[A]" */
    reset_state();
    Input_HandleKey(TOKEN_MTRX_A);
    TEST_ASSERT_TRUE_MESSAGE(strcmp(ExprEditor_GetBuf(), "[A]") == 0, "func: TOKEN_MTRX_A → \"[A]\"");

    /* 16. Function insert advances cursor to end */
    reset_state();
    Input_HandleKey(TOKEN_SIN);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetCursor() == ExprEditor_GetLen(), "func: cursor at end after insert");
}

/* -------------------------------------------------------------------------
 * Group 4: Calc_HandleHistoryKey — UP/DOWN/ENTER/ENTRY/LEFT/RIGHT (13 tests)
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - ENTER evaluates, stores to history, clears expression, and resets recall offset.
 *   - ENTER on empty re-evaluates the last history entry (TI-81 repeat-last behaviour).
 *   - UP increments recall_offset and loads the corresponding history expression.
 *   - LEFT/RIGHT step by one byte; tests use ASCII-only to sidestep UTF-8 multi-byte.
 *   - NOT tested: UP/DOWN cycling past history bounds, UTF-8 cursor stepping.             */
static void test_history_nav(void)
{
    /* 1. ENTER on non-empty expression evaluates it and commits to history */
    reset_state();
    load_expr("2+3");
    uint8_t before = CalcHistory_GetCount();
    Input_HandleKey(TOKEN_ENTER);
    TEST_ASSERT_TRUE_MESSAGE(CalcHistory_GetCount() != before, "nav: ENTER commits an entry");
    TEST_ASSERT_TRUE_MESSAGE(strcmp(newest_entry()->expression, "2+3") == 0, "nav: ENTER stores expression");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->ans, 5.0), "nav: ENTER evaluates 2+3=5");
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetLen() == 0, "nav: ENTER clears expression");
    TEST_ASSERT_TRUE_MESSAGE(CalcHistory_GetRecallOffset() == 0, "nav: ENTER resets recall offset");

    /* 2. ENTER on empty with history re-evaluates last entry */
    reset_state();
    load_expr("4*4");
    Input_HandleKey(TOKEN_ENTER);
    Input_HandleKey(TOKEN_ENTER);   /* empty expr, re-evaluate "4*4" */
    TEST_ASSERT_TRUE_MESSAGE(strcmp(newest_entry()->expression, "4*4") == 0,
                             "nav: ENTER empty re-eval commits 4*4 again");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->ans, 16.0), "nav: ENTER empty re-eval result correct");

    /* 3. UP recalls last history entry */
    reset_state();
    load_expr("7");
    Input_HandleKey(TOKEN_ENTER);
    Input_HandleKey(TOKEN_UP);
    TEST_ASSERT_TRUE_MESSAGE(strcmp(ExprEditor_GetBuf(), "7") == 0, "nav: UP loads last history expression");
    TEST_ASSERT_TRUE_MESSAGE(CalcHistory_GetRecallOffset() == 1, "nav: UP sets recall offset to 1");
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetCursor() == ExprEditor_GetLen(), "nav: UP cursor at end of recalled expression");

    /* 4. DOWN after UP clears expression and resets offset */
    reset_state();
    load_expr("9");
    Input_HandleKey(TOKEN_ENTER);
    Input_HandleKey(TOKEN_UP);
    Input_HandleKey(TOKEN_DOWN);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetLen() == 0, "nav: DOWN clears expression after UP");
    TEST_ASSERT_TRUE_MESSAGE(CalcHistory_GetRecallOffset() == 0, "nav: DOWN resets recall offset to 0");

    /* 5. UP on empty with no history is a no-op */
    reset_state();
    Input_HandleKey(TOKEN_UP);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetLen() == 0, "nav: UP with no history is no-op");
    TEST_ASSERT_TRUE_MESSAGE(CalcHistory_GetRecallOffset() == 0, "nav: UP with no history leaves offset 0");

    /* 6. ENTRY loads the last history entry */
    reset_state();
    load_expr("10");
    Input_HandleKey(TOKEN_ENTER);
    ExprEditor_Clear();
    Input_HandleKey(TOKEN_ENTRY);
    TEST_ASSERT_TRUE_MESSAGE(strcmp(ExprEditor_GetBuf(), "10") == 0, "nav: ENTRY loads last expression");
    TEST_ASSERT_TRUE_MESSAGE(CalcHistory_GetRecallOffset() == 1, "nav: ENTRY sets recall offset to 1");

    /* 7. LEFT moves cursor back one position */
    reset_state();
    load_expr("AB");
    Input_HandleKey(TOKEN_LEFT);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetCursor() == 1, "nav: LEFT moves cursor back by 1");

    /* 8. LEFT at position 0 is a no-op */
    reset_state();
    load_expr("X");
    ExprEditor_SetCursor(0);
    Input_HandleKey(TOKEN_LEFT);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetCursor() == 0, "nav: LEFT at 0 is no-op");

    /* 9. RIGHT moves cursor forward */
    reset_state();
    load_expr("AB");
    ExprEditor_SetCursor(0);
    Input_HandleKey(TOKEN_RIGHT);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetCursor() == 1, "nav: RIGHT moves cursor forward by 1");

    /* 10. RIGHT at end is a no-op */
    reset_state();
    load_expr("X");
    Input_HandleKey(TOKEN_RIGHT);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetCursor() == 1, "nav: RIGHT at end is no-op");

    /* 11. ENTER evaluates a simple expression correctly */
    reset_state();
    load_expr("3*3");
    Input_HandleKey(TOKEN_ENTER);
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->ans, 9.0), "nav: ENTER evaluates 3*3=9");

    /* 12. ANS is updated after ENTER */
    reset_state();
    load_expr("6+6");
    Input_HandleKey(TOKEN_ENTER);
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->ans, 12.0), "nav: ans updated after ENTER 6+6=12");

    /* 13. History expression matches what was typed */
    reset_state();
    load_expr("1+1");
    Input_HandleKey(TOKEN_ENTER);
    TEST_ASSERT_TRUE_MESSAGE(strcmp(newest_entry()->expression, "1+1") == 0, "nav: history expression stored verbatim");
}

/* -------------------------------------------------------------------------
 * Group 5: handle_clear_key — TOKEN_CLEAR (3 tests)
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - CLEAR zeroes expr_len, resets cursor_pos to 0, and null-terminates the buffer.
 *   - CLEAR on an already-empty expression is a no-op (no crash, state unchanged).
 *   - CLEAR does not modify history (history is only written by ENTER and Disp).
 *   - NOT tested: CLEAR while sto_pending is true.                                        */
static void test_clear_key(void)
{
    /* 1. CLEAR resets expression, expr_len, and cursor_pos */
    reset_state();
    load_expr("123+456");
    Input_HandleKey(TOKEN_CLEAR);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetLen() == 0, "clear: expr_len reset to 0");
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetCursor() == 0, "clear: cursor_pos reset to 0");
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetBuf()[0] == '\0', "clear: expression string empty");

    /* 2. CLEAR on already-empty expression is a no-op (no crash) */
    reset_state();
    Input_HandleKey(TOKEN_CLEAR);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetLen() == 0, "clear: no-op on empty expression");

    /* 3. CLEAR does not affect history */
    reset_state();
    load_expr("5");
    Input_HandleKey(TOKEN_ENTER);
    load_expr("99");
    uint8_t before = CalcHistory_GetCount();
    Input_HandleKey(TOKEN_CLEAR);
    TEST_ASSERT_TRUE_MESSAGE(CalcHistory_GetCount() == before, "clear: history unchanged after CLEAR");
    TEST_ASSERT_TRUE_MESSAGE(strcmp(newest_entry()->expression, "5") == 0, "clear: history entry intact");
}

/* -------------------------------------------------------------------------
 * Group 6: handle_sto_key — TOKEN_STO
 * ---------------------------------------------------------------------- */

/* Invariants (guidebook p. 1-20):
 *   - STO copies the arrow into the expression; on a blank line, after ANS.
 *   - The keyboard is then set for one letter (MODE_ALPHA).                 */
static void test_sto_key(void)
{
    reset_state();
    load_expr("42");
    Input_HandleKey(TOKEN_STO);
    TEST_ASSERT_EQUAL_STRING("42→", ExprEditor_GetBuf());
    TEST_ASSERT_EQUAL_INT(MODE_ALPHA, Calc_GetMode());

    reset_state();
    Input_HandleKey(TOKEN_STO);
    TEST_ASSERT_EQUAL_STRING("Ans→", ExprEditor_GetBuf());
}

/* -------------------------------------------------------------------------
 * Group 7: INSERT toggle and DEL key (5 tests)
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - TOKEN_INS toggles insert_mode (false↔true); does not affect expression content.
 *   - TOKEN_DEL removes the character at the cursor (p. 1-12); the cursor stays.
 *     After the last character there is none: DEL does nothing.
 *   - DEL on empty expression is a no-op (expr_len stays 0, no crash).
 *   - NOT tested: DEL of a multi-byte UTF-8 character (must remove all N bytes, step to start). */
static void test_ins_del(void)
{
    /* 1. TOKEN_INS toggles insert_mode from false to true */
    reset_state();
    TEST_ASSERT_TRUE_MESSAGE(Calc_GetInsertMode() == false, "ins: insert_mode initially false");
    Input_HandleKey(TOKEN_INS);
    TEST_ASSERT_TRUE_MESSAGE(Calc_GetInsertMode() == true, "ins: TOKEN_INS enables insert_mode");

    /* 2. TOKEN_INS again reverts insert_mode */
    Input_HandleKey(TOKEN_INS);
    TEST_ASSERT_TRUE_MESSAGE(Calc_GetInsertMode() == false, "ins: second TOKEN_INS disables insert_mode");

    /* 3. TOKEN_DEL after the last character does nothing */
    reset_state();
    load_expr("AB");
    Input_HandleKey(TOKEN_DEL);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("AB", ExprEditor_GetBuf(), "del: nothing at the end of the line");
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetCursor() == 2, "del: cursor_pos after DEL");

    /* 4. TOKEN_DEL on empty expression is a no-op */
    reset_state();
    Input_HandleKey(TOKEN_DEL);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetLen() == 0, "del: DEL on empty is no-op");

    /* 5. TOKEN_DEL with cursor in middle removes the right character */
    reset_state();
    load_expr("ABC");
    ExprEditor_SetCursor(2);
    Input_HandleKey(TOKEN_DEL);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("AB", ExprEditor_GetBuf(), "del: mid-cursor DEL takes the character at the cursor");
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetCursor() == 2, "del: the cursor stays");
}

/* -------------------------------------------------------------------------
 * Group 8: dispatch — Input_HandleKey routes tokens to correct mode (7 tests)
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - Menu-open tokens set current_mode to the corresponding menu mode constant.
 *   - TOKEN_GRAPH → MODE_GRAPH_FREE_CURSOR; TOKEN_TRACE → MODE_GRAPH_TRACE.
 *   - NOT tested: 2nd-function tokens (DRAW, STAT, VARS, Y_VARS, RANGE) — some are in Group 10.
 *   - NOT tested: TOKEN_ON (power-off path requires hardware or a special stub).          */
static void test_dispatch(void)
{
    /* 1. TOKEN_MATH opens MATH menu (current_mode → MODE_MATH_MENU) */
    reset_state();
    Input_HandleKey(TOKEN_MATH);
    TEST_ASSERT_TRUE_MESSAGE(Calc_GetMode() == MODE_MATH_MENU, "dispatch: TOKEN_MATH → MODE_MATH_MENU");

    /* 2. TOKEN_TEST opens TEST menu */
    reset_state();
    Input_HandleKey(TOKEN_TEST);
    TEST_ASSERT_TRUE_MESSAGE(Calc_GetMode() == MODE_TEST_MENU, "dispatch: TOKEN_TEST → MODE_TEST_MENU");

    /* 3. TOKEN_MATRX opens MATRIX menu */
    reset_state();
    Input_HandleKey(TOKEN_MATRX);
    TEST_ASSERT_TRUE_MESSAGE(Calc_GetMode() == MODE_MATRIX_MENU, "dispatch: TOKEN_MATRX → MODE_MATRIX_MENU");

    /* 4. TOKEN_PRGM opens PRGM menu */
    reset_state();
    Input_HandleKey(TOKEN_PRGM);
    TEST_ASSERT_TRUE_MESSAGE(Calc_GetMode() == MODE_PRGM_MENU, "dispatch: TOKEN_PRGM → MODE_PRGM_MENU");

    /* 5. TOKEN_MODE switches to MODE_MODE_SCREEN */
    reset_state();
    Input_HandleKey(TOKEN_MODE);
    TEST_ASSERT_TRUE_MESSAGE(Calc_GetMode() == MODE_MODE_SCREEN, "dispatch: TOKEN_MODE → MODE_MODE_SCREEN");

    /* 6. TOKEN_GRAPH navigates to MODE_GRAPH_FREE_CURSOR */
    reset_state();
    Input_HandleKey(TOKEN_GRAPH);
    TEST_ASSERT_TRUE_MESSAGE(Calc_GetMode() == MODE_GRAPH_FREE_CURSOR, "dispatch: TOKEN_GRAPH → MODE_GRAPH_FREE_CURSOR");

    /* 7. TOKEN_TRACE navigates to MODE_GRAPH_TRACE */
    reset_state();
    Input_HandleKey(TOKEN_TRACE);
    TEST_ASSERT_TRUE_MESSAGE(Calc_GetMode() == MODE_GRAPH_TRACE, "dispatch: TOKEN_TRACE → MODE_GRAPH_TRACE");
}

/* -------------------------------------------------------------------------
 * Group 9: multi-step expression building (5 tests)
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - Chained keystrokes build a valid expression; ENTER evaluates and stores to ans.
 *   - ANS auto-prepend on a binary operator after ENTER enables arithmetic continuation.
 *   - handle_sto_pending is dispatched from Dispatch_Token, not Input_HandleKey; the
 *     test manually resets sto_pending to avoid invoking that path.
 *   - NOT tested: expression building in overlay editors (Y=, RANGE, matrix — own handlers). */
static void test_expr_building(void)
{
    /* 1. Digit + operator + digit = evaluable expression */
    reset_state();
    Input_HandleKey(TOKEN_4);
    Input_HandleKey(TOKEN_ADD);
    Input_HandleKey(TOKEN_5);
    Input_HandleKey(TOKEN_ENTER);
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->ans, 9.0), "build: 4+5 evaluates to 9");

    /* 2. sin(0) = 0 (radian mode from reset_state) */
    reset_state();
    CalcState_Get()->degrees = false;
    Input_HandleKey(TOKEN_SIN);
    Input_HandleKey(TOKEN_0);
    Input_HandleKey(TOKEN_R_PAR);
    Input_HandleKey(TOKEN_ENTER);
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->ans, 0.0), "build: sin(0)=0");

    /* 3. ANS is used in subsequent expression */
    reset_state();
    load_expr("10");
    Input_HandleKey(TOKEN_ENTER);
    Input_HandleKey(TOKEN_ADD);   /* empty expr → ANS prepended */
    Input_HandleKey(TOKEN_5);
    Input_HandleKey(TOKEN_ENTER);
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->ans, 15.0), "build: Ans+5=15 (Ans=10)");

    /* 4. STO, a letter and ENTER store the value (keys, as on the calculator) */
    reset_state();
    UiTest_Press("8 STO MATH ENTER");                     /* 8->A */
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars[0], 8.0), "build: 8→A stores 8");

    /* 5. ENTRY immediately after an ENTER recalls correctly */
    reset_state();
    load_expr("2*6");
    Input_HandleKey(TOKEN_ENTER);
    ExprEditor_Clear();
    Input_HandleKey(TOKEN_ENTRY);
    TEST_ASSERT_TRUE_MESSAGE(strcmp(ExprEditor_GetBuf(), "2*6") == 0, "build: ENTRY recalls last expression");
}

/* -------------------------------------------------------------------------
 * Group 10: edge cases (6 tests)
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - TOKEN_COMMA and TOKEN_SPACE insert their characters without ANS prepend.
 *   - Inserting beyond MAX_EXPR_LEN-1 is silently capped (no overflow or crash).
 *   - A division-by-zero expression commits to history with an ERR result (non-fatal).
 *   - NOT tested: TOKEN_ZOOM, TOKEN_DRAW in normal context; these open graph sub-menus.   */
static void test_edge_cases(void)
{
    /* 1. TOKEN_COMMA inserts ',' */
    reset_state();
    Input_HandleKey(TOKEN_COMMA);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetBuf()[0] == ',', "edge: TOKEN_COMMA inserts ','");

    /* 2. TOKEN_SPACE inserts ' ' */
    reset_state();
    Input_HandleKey(TOKEN_SPACE);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetBuf()[0] == ' ', "edge: TOKEN_SPACE inserts ' '");

    /* 3. Long expression does not overflow — fill to near capacity */
    reset_state();
    for (int i = 0; i < MAX_EXPR_LEN - 2; i++)
        Input_HandleKey(TOKEN_1);
    TEST_ASSERT_TRUE_MESSAGE(ExprEditor_GetLen() < MAX_EXPR_LEN, "edge: expression does not overflow MAX_EXPR_LEN");

    /* 4. Evaluating an error expression does not crash */
    reset_state();
    load_expr("1/0");
    uint8_t before = CalcHistory_GetCount();
    Input_HandleKey(TOKEN_ENTER);  /* division by zero — expect no crash */
    TEST_ASSERT_TRUE_MESSAGE(CalcHistory_GetCount() == before, "edge: 1/0 opens the error screen and commits nothing");

    /* 5. TOKEN_Y_EQUALS navigates to MODE_GRAPH_YEQ */
    reset_state();
    Input_HandleKey(TOKEN_Y_EQUALS);
    TEST_ASSERT_TRUE_MESSAGE(Calc_GetMode() == MODE_GRAPH_YEQ, "edge: TOKEN_Y_EQUALS → MODE_GRAPH_YEQ");

    /* 6. TOKEN_RANGE navigates to MODE_GRAPH_RANGE */
    reset_state();
    Input_HandleKey(TOKEN_RANGE);
    TEST_ASSERT_TRUE_MESSAGE(Calc_GetMode() == MODE_GRAPH_RANGE, "edge: TOKEN_RANGE → MODE_GRAPH_RANGE");
}

/* -------------------------------------------------------------------------
 * main
 * ---------------------------------------------------------------------- */
/* -------------------------------------------------------------------------
 * Group 11: graph mode accessors (6 tests)
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - Graph_GetState() returns a pointer to the live GraphState_t; mutations persist.
 *   - Connected/Dot and Sequential/Simultaneous are independent orthogonal flags.
 *   - Default state (after reset) has plot_connected=true and plot_sequential=true.
 *   - NOT tested: parametric mode, polar mode, grid-on flag (separate accessor calls).    */
static void test_graph_mode_accessors(void)
{
    /* 1. Default plot_connected is true (Connected mode) */
    TEST_ASSERT_TRUE_MESSAGE(Graph_GetState()->plot_connected == true,
                             "graph_mode: default plot_connected is true");

    /* 2. Graph_SetConnectedMode(false) sets Dot mode */
    Graph_SetConnectedMode(false);
    TEST_ASSERT_TRUE_MESSAGE(Graph_GetState()->plot_connected == false,
                             "graph_mode: SetConnectedMode(false) → plot_connected false");

    /* 3. Graph_SetConnectedMode(true) restores Connected mode */
    Graph_SetConnectedMode(true);
    TEST_ASSERT_TRUE_MESSAGE(Graph_GetState()->plot_connected == true,
                             "graph_mode: SetConnectedMode(true) → plot_connected true");

    /* 4. Default plot_sequential is true (Sequential mode) */
    TEST_ASSERT_TRUE_MESSAGE(Graph_GetState()->plot_sequential == true,
                             "graph_mode: default plot_sequential is true");

    /* 5. Graph_SetSequentialMode(false) sets Simultaneous mode */
    Graph_SetSequentialMode(false);
    TEST_ASSERT_TRUE_MESSAGE(Graph_GetState()->plot_sequential == false,
                             "graph_mode: SetSequentialMode(false) → plot_sequential false");

    /* 6. Graph_SetSequentialMode(true) restores Sequential mode */
    Graph_SetSequentialMode(true);
    TEST_ASSERT_TRUE_MESSAGE(Graph_GetState()->plot_sequential == true,
                             "graph_mode: SetSequentialMode(true) → plot_sequential true");
}

/* -------------------------------------------------------------------------
 * Group 12: stores, pressed key by key: variables, matrices, Y= (p. 1-20)
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - ENTER runs "value->dest"; the stored value is the result and ANS.
 *   - A store is an entry like any other: ENTRY recalls it, ENTER on a blank
 *     line runs it again (it used to give ERROR 06).
 *   - Errors open the ERROR screen: 16 for a subscript out of range.
 *   - STO then Y-VARS stores the expression's text in a Y= slot.             */
static void test_sto_matrix_yvars(void)
{
    CalcMatrix_t *a = &CalcState_Get()->matrices[0];

    /* A variable, then Last Entry */
    reset_state();
    UiTest_Press("2 STO MATH ENTER");                     /* 2->A */
    TEST_ASSERT_TRUE(NEAR(CalcState_Get()->vars[0], 2.0));
    TEST_ASSERT_EQUAL_STRING("2", UiTest_LastResult());
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("2", UiTest_LastResult());
    UiTest_Press("2nd ENTER");
    TEST_ASSERT_EQUAL_STRING("2→A", ExprEditor_GetBuf());

    /* One element: [A](1,2) */
    reset_state();
    a->rows = 3;
    a->cols = 3;
    UiTest_Press("4 2 STO 2nd 1 ( 1 ALPHA . 2 ) ENTER");
    TEST_ASSERT_TRUE(NEAR(a->data[0][1], 42.0));
    TEST_ASSERT_TRUE(NEAR(CalcState_Get()->ans, 42.0));
    TEST_ASSERT_EQUAL_STRING("42", UiTest_LastResult());

    /* A number fills a whole matrix, which becomes ANS */
    reset_state();
    a->rows = 2;
    a->cols = 2;
    UiTest_Press("7 STO 2nd 1 ENTER");
    TEST_ASSERT_TRUE(NEAR(a->data[0][0], 7.0) && NEAR(a->data[1][1], 7.0));
    TEST_ASSERT_TRUE(CalcState_Get()->ans_is_matrix);   /* a copy of [A] (p. 6-5) */
    TEST_ASSERT_EQUAL_INT(CALC_MATRIX_ANS, (int)CalcState_Get()->ans);
    TEST_ASSERT_TRUE(NEAR(CalcState_Get()->matrices[CALC_MATRIX_ANS].data[1][1], 7.0));

    /* An element outside the matrix: ERROR 16 */
    reset_state();
    a->rows = 2;
    a->cols = 2;
    UiTest_Press("1 STO 2nd 1 ( 3 ALPHA . 1 ) ENTER");
    TEST_ASSERT_EQUAL_INT(MODE_ERROR_SCREEN, UiTest_Mode());

    /* Y-VARS after the arrow copies the name; ENTER runs the store (p. 3-18) */
    reset_state();
    UiTest_Press("1 + 1 STO 2nd VARS");
    TEST_ASSERT_EQUAL_INT(MODE_YVARS_MENU, UiTest_Mode());
    UiTest_Press("1");
    TEST_ASSERT_EQUAL_STRING("1+1" CALC_STORE_ARROW "Y\xE2\x82\x81", ExprEditor_GetBuf());
}

/* VARS RNG copies Xmin's name, so a value in E notation is read whole when
 * the line runs, never as the variable E. */
static void test_vars_value_in_e_notation(void)
{
    reset_state();
    UiTest_Press("RANGE CLEAR . 0 0 0 0 1 ENTER 2nd CLEAR");   /* Xmin .00001: 1E-5 */
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 1e-5, Graph_GetState()->x_min);
    CalcState_Get()->vars['E' - 'A'] = 5.0;
    UiTest_Press("VARS RIGHT RIGHT RIGHT RIGHT ENTER ENTER");   /* RNG: Xmin */
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 1e-5, CalcState_Get()->ans);
}

/* -------------------------------------------------------------------------
 * Group 13: menu-to-menu return chain (Follow-up #1) (8 tests)
 *
 * When Input_HandleKey is reached via a menu passthrough (on_cancel already
 * restored current_mode to the origin), the new menu must receive that origin
 * as return_to, not the hardcoded MODE_NORMAL.  The stubs discard return_to so
 * the observable here is that the correct menu mode is set; the return_to value
 * is verified by the code path: Calc_GetMode() == origin at call time.
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - Menu-open tokens work correctly when current_mode is already a non-NORMAL origin
 *     (e.g. MODE_GRAPH_YEQ after on_cancel restored it) — the correct menu mode is set.
 *   - return_to is set to the origin so the menu can restore it on cancel.
 *   - NOT tested: nested menu chains (menu A → menu B → back to A), NORMAL as origin.    */
static void test_menu_return_chain(void)
{
    /* Simulate the post-cancel state: on_cancel ran and restored current_mode
     * to MODE_GRAPH_YEQ before Input_HandleKey was called.  Each menu key
     * must still open the correct menu (return_to = MODE_GRAPH_YEQ is passed). */

    /* 1. MATH from YEQ context */
    reset_state();
    Calc_SetMode(MODE_GRAPH_YEQ);
    Input_HandleKey(TOKEN_MATH);
    TEST_ASSERT_TRUE_MESSAGE(Calc_GetMode() == MODE_MATH_MENU, "chain: MATH opens from YEQ context");

    /* 2. TEST from YEQ context */
    reset_state();
    Calc_SetMode(MODE_GRAPH_YEQ);
    Input_HandleKey(TOKEN_TEST);
    TEST_ASSERT_TRUE_MESSAGE(Calc_GetMode() == MODE_TEST_MENU, "chain: TEST opens from YEQ context");

    /* 3. MATRX from YEQ context */
    reset_state();
    Calc_SetMode(MODE_GRAPH_YEQ);
    Input_HandleKey(TOKEN_MATRX);
    TEST_ASSERT_TRUE_MESSAGE(Calc_GetMode() == MODE_MATRIX_MENU, "chain: MATRX opens from YEQ context");

    /* 4. STAT from YEQ context */
    reset_state();
    Calc_SetMode(MODE_GRAPH_YEQ);
    Input_HandleKey(TOKEN_STAT);
    TEST_ASSERT_TRUE_MESSAGE(Calc_GetMode() == MODE_STAT_MENU, "chain: STAT opens from YEQ context");

    /* 5. DRAW from YEQ context */
    reset_state();
    Calc_SetMode(MODE_GRAPH_YEQ);
    Input_HandleKey(TOKEN_DRAW);
    TEST_ASSERT_TRUE_MESSAGE(Calc_GetMode() == MODE_DRAW_MENU, "chain: DRAW opens from YEQ context");

    /* 6. VARS from YEQ context */
    reset_state();
    Calc_SetMode(MODE_GRAPH_YEQ);
    Input_HandleKey(TOKEN_VARS);
    TEST_ASSERT_TRUE_MESSAGE(Calc_GetMode() == MODE_VARS_MENU, "chain: VARS opens from YEQ context");

    /* 7. Y_VARS from YEQ context */
    reset_state();
    Calc_SetMode(MODE_GRAPH_YEQ);
    Input_HandleKey(TOKEN_Y_VARS);
    TEST_ASSERT_TRUE_MESSAGE(Calc_GetMode() == MODE_YVARS_MENU, "chain: Y_VARS opens from YEQ context");

    /* 8. PRGM from YEQ context */
    reset_state();
    Calc_SetMode(MODE_GRAPH_YEQ);
    Input_HandleKey(TOKEN_PRGM);
    TEST_ASSERT_TRUE_MESSAGE(Calc_GetMode() == MODE_PRGM_MENU, "chain: PRGM opens from YEQ context");
}

/* -------------------------------------------------------------------------
 * Program errors and ON, through the real screens (guidebook p. 8-7)
 * ---------------------------------------------------------------------- */

static void run_program_1(const char *body)
{
    Prgm_ClearSlot(0);
    Prgm_SetName(0, "T");
    Prgm_SetBody(0, body);
    Prgm_RunStart(0);
}

/* Goto Error puts the cursor on an operator without its operand, on the
 * Home screen and in a program line (p. 1-26): the 5 typed replaces it. */
static void test_goto_a_missing_operand(void)
{
    reset_state();
    UiTest_Press("CLEAR 2 + * 3 ENTER");
    TEST_ASSERT_EQUAL_INT(MODE_ERROR_SCREEN, UiTest_Mode());
    UiTest_Press("1 5");
    TEST_ASSERT_EQUAL_STRING("2+53", ExprEditor_GetBuf());

    reset_state();
    run_program_1("1→A\n4-/2");
    UiTest_Press("1");
    TEST_ASSERT_EQUAL_INT(MODE_PRGM_EDITOR, UiTest_Mode());
    UiTest_Press("5");
    TEST_ASSERT_EQUAL_STRING("1→A\n4-52", Prgm_GetBody(0));
}

static void test_program_errors(void)
{
    /* An error stops the program on the ERROR screen; 1 (Goto) opens the editor */
    reset_state();
    run_program_1("1→A\n(+)\n2→B");
    TEST_ASSERT_EQUAL_INT(MODE_ERROR_SCREEN, UiTest_Mode());
    TEST_ASSERT_TRUE(NEAR(CalcState_Get()->vars['B' - 'A'], 0.0));
    UiTest_Press("1");
    TEST_ASSERT_EQUAL_INT(MODE_PRGM_EDITOR, UiTest_Mode());

    /* ON at Pause: ERROR 13; 2 (Quit) goes to the home screen */
    reset_state();
    run_program_1("Pause\n1→A");
    TEST_ASSERT_EQUAL_INT(MODE_PRGM_RUNNING, UiTest_Mode());
    UiTest_Press("ON");
    TEST_ASSERT_EQUAL_INT(MODE_ERROR_SCREEN, UiTest_Mode());
    UiTest_Press("2");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    TEST_ASSERT_TRUE(NEAR(CalcState_Get()->vars[0], 0.0));

    /* CLEAR is not a break: the program goes on after ENTER */
    reset_state();
    run_program_1("Pause\n1→A");
    UiTest_Press("CLEAR");
    TEST_ASSERT_EQUAL_INT(MODE_PRGM_RUNNING, UiTest_Mode());
    UiTest_Press("ENTER");
    TEST_ASSERT_TRUE(NEAR(CalcState_Get()->vars[0], 1.0));
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());

    /* A bad entry at Input stops the program on the ERROR screen */
    reset_state();
    run_program_1("Input A\n1→B");
    UiTest_Press("( + ENTER");
    TEST_ASSERT_EQUAL_INT(MODE_ERROR_SCREEN, UiTest_Mode());
    UiTest_Press("2");
    TEST_ASSERT_TRUE(NEAR(CalcState_Get()->vars['B' - 'A'], 0.0));
}


/* -------------------------------------------------------------------------
 * Naming a new program (guidebook p. 8-4): PRGM EDIT on an empty slot.
 * Alpha-lock is on, so MATH/MATRX/PRGM type A/B/C and 3 types θ; ALPHA
 * turns it off for digits and '.'. At most PRGM_NAME_LEN characters.
 * ---------------------------------------------------------------------- */

static void open_name_entry(void)
{
    reset_state();
    Prgm_ClearSlot(0);
    UiTest_Press("PRGM RIGHT ENTER");
    TEST_ASSERT_EQUAL_INT(MODE_ALPHA_LOCK, UiTest_Mode());
}

static void test_program_name_entry(void)
{
    open_name_entry();
    UiTest_Press("MATH MATRX 3");                  /* "ABθ" */
    UiTest_Press("LEFT LEFT DEL");                 /* cursor on B; DEL takes it */
    UiTest_Press("INS ALPHA 1 .");                 /* inserted before θ: "A1.θ" */
    UiTest_Press("RIGHT ENTER");                   /* ENTER saves and opens the editor */
    TEST_ASSERT_EQUAL_INT(MODE_PRGM_EDITOR, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("A1.\xCE\xB8", Prgm_GetName(0));

    /* alpha-lock on the home screen: letters, and ENTER still evaluates */
    reset_state();
    CalcState_Get()->vars[0] = 7.0;
    UiTest_Press("2nd ALPHA MATH ENTER");
    TEST_ASSERT_EQUAL_STRING("7", UiTest_LastResult());

    /* eight characters at most */
    open_name_entry();
    UiTest_Press("MATH MATH MATH MATH MATH MATH MATH MATH MATH MATH");
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_STRING("AAAAAAAA", Prgm_GetName(0));

    /* CLEAR or PRGM cancels: back to the menu, nothing saved */
    open_name_entry();
    UiTest_Press("MATH ALPHA CLEAR");
    TEST_ASSERT_EQUAL_INT(MODE_PRGM_MENU, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("", Prgm_GetName(0));
    open_name_entry();
    UiTest_Press("MATH ALPHA PRGM");
    TEST_ASSERT_EQUAL_INT(MODE_PRGM_MENU, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("", Prgm_GetName(0));

    /* DOWN also saves and goes into the body */
    open_name_entry();
    UiTest_Press("MATH ALPHA DOWN");
    TEST_ASSERT_EQUAL_INT(MODE_PRGM_EDITOR, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("A", Prgm_GetName(0));
}

/* -------------------------------------------------------------------------
 * Last Entry (guidebook p. 1-23), through real key presses
 * ---------------------------------------------------------------------- */

static void test_last_entry_keys(void)
{
    /* Right after RESET there is no last entry: "Mem cleared" is a message,
     * and ENTER used to re-evaluate its empty expression ("Syntax error"). */
    reset_state();
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_STRING("", UiTest_LastResult());
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    UiTest_Press("2nd ENTER");
    TEST_ASSERT_EQUAL_INT(0, ExprEditor_GetLen());

    /* ENTER on a blank line executes the last entry again. */
    UiTest_Press("3 ENTER");
    UiTest_Press("2nd (-) * 3 ENTER");                    /* ANS*3 */
    TEST_ASSERT_EQUAL_STRING("9", UiTest_LastResult());
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_STRING("27", UiTest_LastResult());

    /* CLEAR blanks the screen but keeps the last entry. */
    UiTest_Press("CLEAR");
    TEST_ASSERT_EQUAL_STRING("", UiTest_LastResult());
    UiTest_Press("2nd ENTER");
    TEST_ASSERT_EQUAL_STRING("Ans*3", ExprEditor_GetBuf());
}

/* -------------------------------------------------------------------------
 * The home screen keeps earlier entries (guidebook p. 1-6, "The Display")
 * ---------------------------------------------------------------------- */

static void test_home_screen_shows_earlier_entries(void)
{
    /* Each entry stays on screen; the next one goes below it. */
    reset_state();
    UiTest_Press("1 + 1 ENTER 2 * 3 ENTER 7 - 4 ENTER");
    TEST_ASSERT_EQUAL_STRING("1+1", UiTest_ScreenRow(0));
    TEST_ASSERT_EQUAL_STRING("2", UiTest_ScreenRow(1));
    TEST_ASSERT_EQUAL_STRING("2*3", UiTest_ScreenRow(2));
    TEST_ASSERT_EQUAL_STRING("6", UiTest_ScreenRow(3));
    TEST_ASSERT_EQUAL_STRING("7-4", UiTest_ScreenRow(4));
    TEST_ASSERT_EQUAL_STRING("3", UiTest_ScreenRow(5));
    TEST_ASSERT_EQUAL_STRING("", UiTest_ScreenRow(6));   /* the entry line */

    /* When all eight lines are filled, text scrolls off the top. */
    UiTest_Press("8 ENTER 9 ENTER");
    TEST_ASSERT_EQUAL_STRING("6", UiTest_ScreenRow(0));
    TEST_ASSERT_EQUAL_STRING("7-4", UiTest_ScreenRow(1));
    TEST_ASSERT_EQUAL_STRING("9", UiTest_ScreenRow(5));
    TEST_ASSERT_EQUAL_STRING("9", UiTest_ScreenRow(6));
    TEST_ASSERT_EQUAL_STRING("", UiTest_ScreenRow(7));

    /* Recall still reaches only the last entry (p. 1-23). */
    UiTest_Press("UP UP");
    TEST_ASSERT_EQUAL_STRING("9", ExprEditor_GetBuf());

    /* CLEAR blanks every line. */
    UiTest_Press("CLEAR CLEAR");
    for (int row = 0; row < 8; row++)
        TEST_ASSERT_EQUAL_STRING("", UiTest_ScreenRow(row));
}

/* -------------------------------------------------------------------------
 * The MODE screen's second column lines up
 * ---------------------------------------------------------------------- */

/* Leftmost lit pixel of MODE row @p row right of x = 150 (its second option). */
static int mode_second_option_x(int row)
{
    for (int x = 150; x < 320; x++)
        for (int y = row * 30; y < row * 30 + 28; y++)
            if (UiTest_Pixel(x, y) != 0) return x;
    return -1;
}

static void test_mode_screen_columns(void)
{
    /* Radian/Degree to Rect/Pol: the second choices start in one column. */
    reset_state();
    UiTest_Press("MODE");
    int col = mode_second_option_x(2);   /* Degree */
    TEST_ASSERT_TRUE(col > 0);
    for (int row = 3; row < 8; row++) {
        char msg[32];
        snprintf(msg, sizeof(msg), "MODE row %d", row);
        TEST_ASSERT_INT_WITHIN_MESSAGE(3, col, mode_second_option_x(row), msg);
    }
    UiTest_Press("2nd CLEAR");
}

void setUp(void)
{
}

void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_digit_key);
    RUN_TEST(test_arithmetic_op);
    RUN_TEST(test_function_insert);
    RUN_TEST(test_history_nav);
    RUN_TEST(test_clear_key);
    RUN_TEST(test_sto_key);
    RUN_TEST(test_ins_del);
    RUN_TEST(test_dispatch);
    RUN_TEST(test_expr_building);
    RUN_TEST(test_edge_cases);
    RUN_TEST(test_graph_mode_accessors);
    RUN_TEST(test_sto_matrix_yvars);
    RUN_TEST(test_menu_return_chain);
    RUN_TEST(test_program_name_entry);
    RUN_TEST(test_last_entry_keys);
    RUN_TEST(test_home_screen_shows_earlier_entries);
    RUN_TEST(test_mode_screen_columns);
    RUN_TEST(test_goto_a_missing_operand);
    RUN_TEST(test_program_errors);
    RUN_TEST(test_vars_value_in_e_notation);
    return UNITY_END();
}
