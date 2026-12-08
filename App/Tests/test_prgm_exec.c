/**
 * @file    test_prgm_exec.c
 * @brief   Host-compiled unit tests for the prgm_exec.c executor.
 *
 * Build and run (no ARM toolchain required):
 *   cmake -S App/Tests -B build/tests && cmake --build build/tests
 *   ./build/tests/test_prgm_exec
 *
 * Returns 0 on all pass, 1 on any failure.
 *
 * Testing strategy:
 *   - Programs are loaded into slot 0 (ID "1") via Prgm_SetName/Prgm_SetBody.
 *   - Prgm_RunStart(0) runs the program synchronously.
 *   - Observables: Prgm_IsRunning(), CalcState_Get()->vars[], CalcState_Get()->ans,
 *     s_disp, the lines the program displayed, and s_graph, the MODE graph
 *     settings it sent (its PrgmOutput_t).
 *   - Not running after the run = the program completed.
 *   - Still running = it is waiting (Pause/Input/Prompt).
 *   - Built against the core library only, no LVGL: the executor cannot
 *     reach the UI.
 *
 * Coverage gaps (intentional): Prgm_ContinueAfterInput / Prgm_ResumeAfterPause flows
 * (require simulating UI-side input entry while the program waits); DispGraph/ClrDraw
 * pixel verification (no canvas in host tests — callback is wired but not verifiable);
 * graph-exploration Input (input_graph stub is a no-op in test builds).
 */

#include "unity.h"
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "prgm_exec.h"          /* ProgramStore_t, Prgm_RunStart, etc. */
#include "calc_history.h"
#include "calc_state.h"
#include "calc_test_ctx.h"

/* -------------------------------------------------------------------------
 * The program's output, as the home screen would show it: Disp and Input
 * add a line; ClrHome empties the screen.
 * ---------------------------------------------------------------------- */

static struct {
    int  count;                    /* lines since the screen was cleared */
    char text[MAX_EXPR_LEN];       /* the last line: text (left) ...     */
    char result[MAX_RESULT_LEN];   /* ... or a value (right)             */
} s_disp;

/* Press ON after this many Disp lines (0: never): a break mid-program. */
static int s_break_after;

static void test_disp_text(const char *line, const char *result)
{
    s_disp.count++;
    if (s_break_after > 0 && s_disp.count == s_break_after) (void)Prgm_OnPressed();
    snprintf(s_disp.text, sizeof(s_disp.text), "%s", line);
    snprintf(s_disp.result, sizeof(s_disp.result), "%s", result);
}

static void test_clr_home(void) { memset(&s_disp, 0, sizeof(s_disp)); }

/* The error that stopped the program, and where (guidebook p. 8-7). */
static struct {
    CalcError_t err;
    uint8_t     slot;
    uint16_t    line;
    int         count;
} s_error;

static void test_error(CalcError_t err, uint8_t slot, uint16_t line, uint16_t offset)
{
    (void)offset;
    s_error.err  = err;
    s_error.slot = slot;
    s_error.line = line;
    s_error.count++;
}

static void        test_none(void) {}
static CalcError_t test_graph(void) { return CALC_OK; }

/* The MODE graph settings the program sent, -1 = never sent. */
static int s_graph[PRGM_GRAPH_POLAR + 1];

static void test_graph_mode(PrgmGraphSetting_t setting, bool on) { s_graph[setting] = on ? 1 : 0; }

static const PrgmOutput_t k_test_output = {
    .disp_text   = test_disp_text,
    .prog_done   = test_none,
    .clr_home    = test_clr_home,
    .disp_graph  = test_graph,
    .show_home   = test_none,
    .input_ready = test_none,
    .input_graph = test_graph,
    .error       = test_error,
    .graph_mode  = test_graph_mode,
};

#define NEAR(a, b) (fabs((double)(a) - (double)(b)) < 1e-4)

/* -------------------------------------------------------------------------
 * Helpers
 * ---------------------------------------------------------------------- */

/** Reset all observable state before each test group. */
static void reset_state(void)
{
    for (int i = 0; i < 26; i++)
        CalcState_Get()->vars[i] = 0.0;
    CalcState_Get()->ans           = 0.0;
    CalcState_Get()->ans_is_matrix = false;
    CalcState_Get()->degrees       = false;
    CalcHistory_Init();
    memset(&s_disp, 0, sizeof(s_disp));
    memset(&s_error, 0, sizeof(s_error));
    memset(s_graph, 0xff, sizeof(s_graph));
    s_break_after = 0;
    for (uint8_t s = 0; s < PRGM_MAX_PROGRAMS; s++)
        Prgm_ClearSlot(s);
    Prgm_ResetExecutionState();
    Prgm_SetOutput(&k_test_output);
}

/**
 * Load @p body into slot 0 and run it.  Uses slot name "P" so that
 * PrgmUi_SlotIsUsed(0) returns true and the slot ID is "1".
 */
static void run_program(const char *body)
{
    Prgm_SetName(0, "P");
    Prgm_SetBody(0, body);
    Prgm_RunStart(0);
}

/* -------------------------------------------------------------------------
 * Group 1: Goto / Lbl (5 tests)
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - Goto transfers control to the line immediately after the matching Lbl; intervening lines skipped.
 *   - Goto to a non-existent label terminates the program cleanly (no crash, mode=NORMAL).
 *   - Lbl is a no-op during sequential execution — it does not consume or alter state.
 *   - NOT tested: two Goto statements jumping to the same label.                          */
static void test_goto_lbl(void)
{
    /* 1. Goto jumps past lines to Lbl */
    reset_state();
    run_program("Goto A\n99→B\nLbl A\n5→C");
    TEST_ASSERT_FALSE_MESSAGE(Prgm_IsRunning(), "goto: program completes");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['C' - 'A'], 5.0), "goto: C=5 after label");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['B' - 'A'], 0.0), "goto: B skipped");

    /* 2. Goto to first line loops once then runs forward */
    reset_state();
    CalcState_Get()->vars['A' - 'A'] = 0.0;
    run_program("1→A\nGoto B\n99→A\nLbl B\n2→C");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['C' - 'A'], 2.0), "goto: first-line label reached");

    /* 3. Label is a no-op during sequential execution */
    reset_state();
    run_program("3→A\nLbl X\n4→B");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 3.0), "lbl: A=3 sequential");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['B' - 'A'], 4.0), "lbl: B=4 sequential");

    /* 4. Goto an undefined label: ERROR 14 at the Goto (guidebook p. B-5) */
    reset_state();
    run_program("1→B\nGoto Z\n5→A");
    TEST_ASSERT_EQUAL_INT_MESSAGE(CALC_ERR_PRGM_NO_LABEL, s_error.err, "goto: ERROR 14");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, s_error.line, "goto: error at line 2");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 0.0), "goto: program stopped");

    /* 5. Goto forward to end of program */
    reset_state();
    run_program("Goto E\n1→A\n2→B\nLbl E\n7→C");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['C' - 'A'], 7.0), "goto: forward to end label");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 0.0), "goto: A skipped");
}

/* -------------------------------------------------------------------------
 * Group 2: If single-line (5 tests)
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - A false condition skips exactly one line (the line immediately following If).
 *   - A true condition executes the next line and continues normally.
 *   - If at the last line of the program with no following statement does not crash.
 *   - NOT tested: nested If (Then/Else are removed per TI-81 spec — only single-line If exists). */
static void test_if_single(void)
{
    /* 1. Condition true: next line executes */
    reset_state();
    run_program("1→A\nIf A=1\n5→B");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['B' - 'A'], 5.0), "if-single: true executes next");

    /* 2. Condition false: next line skipped */
    reset_state();
    run_program("0→A\nIf A=1\n5→B\n9→C");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['B' - 'A'], 0.0), "if-single: false skips next");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['C' - 'A'], 9.0), "if-single: line after skip runs");

    /* 3. Condition evaluates expression */
    reset_state();
    run_program("3→A\nIf A>2\n1→B");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['B' - 'A'], 1.0), "if-single: A>2 true");

    /* 4. Condition false skips exactly one line */
    reset_state();
    run_program("0→A\nIf A\n1→B\n2→C");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['B' - 'A'], 0.0), "if-single: skip one line");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['C' - 'A'], 2.0), "if-single: two lines after still run");

    /* 5. If at end of program (no next line — no crash) */
    reset_state();
    run_program("1→A\nIf A");
    TEST_ASSERT_FALSE_MESSAGE(Prgm_IsRunning(), "if-single: at end of program no crash");
}

/* -------------------------------------------------------------------------
 * Group 6: IS> / DS< (6 tests)
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - IS>(var, t): increments var FIRST then skips the next line only if new value > t (strict).
 *   - DS<(var, t): decrements var FIRST then skips the next line only if new value < t (strict).
 *   - At-threshold: IS> with new value == t does NOT skip; DS< with new value == t does NOT skip.
 *   - NOT tested: IS>/DS< at the last line of a program (no next line to skip).           */
static void test_is_ds(void)
{
    /* 1. IS>: increments var and skips next line when > threshold */
    reset_state();
    CalcState_Get()->vars['A' - 'A'] = 2.0;
    run_program("IS>(A,2\n1→B\n9→C");
    /* A: 2+1=3 > 2 → skip line "1->B"; C=9 runs */
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 3.0), "IS>: incremented");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['B' - 'A'], 0.0), "IS>: next line skipped");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['C' - 'A'], 9.0), "IS>: line after skip runs");

    /* 2. IS>: increments but does NOT skip when <= threshold */
    reset_state();
    CalcState_Get()->vars['A' - 'A'] = 0.0;
    run_program("IS>(A,2\n1→B\n9→C");
    /* A: 0+1=1 <= 2 → do NOT skip; B=1, C=9 */
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 1.0), "IS>: incremented no-skip");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['B' - 'A'], 1.0), "IS>: next line NOT skipped");

    /* 3. IS>: threshold exact — 1+1=2 is NOT > 2, so no skip */
    reset_state();
    CalcState_Get()->vars['A' - 'A'] = 1.0;
    run_program("IS>(A,2\n1→B");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 2.0), "IS>: at threshold no skip");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['B' - 'A'], 1.0), "IS>: B set at threshold");

    /* 4. DS<: decrements and skips when < threshold */
    reset_state();
    CalcState_Get()->vars['A' - 'A'] = 1.0;
    run_program("DS<(A,1\n1→B\n9→C");
    /* A: 1-1=0 < 1 → skip "1->B" */
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 0.0), "DS<: decremented");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['B' - 'A'], 0.0), "DS<: next line skipped");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['C' - 'A'], 9.0), "DS<: line after skip runs");

    /* 5. DS<: does NOT skip when >= threshold */
    reset_state();
    CalcState_Get()->vars['A' - 'A'] = 5.0;
    run_program("DS<(A,1\n1→B");
    /* A: 5-1=4 >= 1 → no skip */
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 4.0), "DS<: decremented no-skip");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['B' - 'A'], 1.0), "DS<: B set no-skip");

    /* 6. DS<: threshold exact — 2-1=1 NOT < 1, so no skip */
    reset_state();
    CalcState_Get()->vars['A' - 'A'] = 2.0;
    run_program("DS<(A,1\n1→B");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 1.0), "DS<: at threshold no skip");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['B' - 'A'], 1.0), "DS<: B set at threshold");
}

/* -------------------------------------------------------------------------
 * Group 7: Stop / Pause / Return (5 tests)
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - Stop terminates the program; subsequent lines do not execute; mode=NORMAL.
 *   - Pause suspends without executing lines after it; mode=PRGM_RUNNING.
 *   - Normal end (falling off the last line) is equivalent to Stop — mode=NORMAL.
 *   - NOT tested: Pause resume path (requires Prgm_ContinueAfterInput from the UI side). */
static void test_stop_pause_return(void)
{
    /* 1. Stop halts program — following lines do not run */
    reset_state();
    run_program("5→A\nStop\n9→A");
    TEST_ASSERT_FALSE_MESSAGE(Prgm_IsRunning(), "stop: program completes");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 5.0), "stop: A=5 before stop");

    /* 2. Pause suspends execution (MODE_PRGM_RUNNING) */
    reset_state();
    run_program("3→A\nPause\n9→A");
    TEST_ASSERT_TRUE_MESSAGE(Prgm_IsRunning(), "pause: mode is RUNNING");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 3.0), "pause: A=3 before pause");

    /* 3. Stop after some computation */
    reset_state();
    run_program("1→A\n2→B\nStop\n3→C");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 1.0), "stop: A set");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['B' - 'A'], 2.0), "stop: B set");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['C' - 'A'], 0.0), "stop: C not set");

    /* 5. Program ends normally without explicit Stop */
    reset_state();
    run_program("1→A\n2→B");
    TEST_ASSERT_FALSE_MESSAGE(Prgm_IsRunning(), "normal end: mode NORMAL");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 1.0), "normal end: A=1");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['B' - 'A'], 2.0), "normal end: B=2");
}

/* -------------------------------------------------------------------------
 * Group 8: STO
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - "expr->VAR" evaluates the left side and stores the result; updates ans.
 *   - A syntax error in the expression leaves the variable unchanged; mode=NORMAL (non-fatal).
 *   - Programs store through calc_store.c, as the home screen does: matrices,
 *     elements with expression subscripts, θ (more in test_calc_store.c).  */
static void test_sto(void)
{
    /* 1. Literal STO: 3->A */
    reset_state();
    run_program("3→A");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 3.0), "sto: 3→A");

    /* 2. Expression STO: 1+2->B */
    reset_state();
    run_program("1+2→B");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['B' - 'A'], 3.0), "sto: 1+2→B");

    /* 3. STO updates ANS */
    reset_state();
    run_program("7→A");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->ans, 7.0), "sto: updates ans");

    /* 4. STO chain: A+1->A */
    reset_state();
    CalcState_Get()->vars['A' - 'A'] = 5.0;
    run_program("A+1→A");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 6.0), "sto: A+1→A");

    /* 5. Multiple STO in sequence */
    reset_state();
    run_program("1→A\n2→B\n3→C");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 1.0), "sto: multi A=1");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['B' - 'A'], 2.0), "sto: multi B=2");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['C' - 'A'], 3.0), "sto: multi C=3");

    /* 6. STO does not run on syntax error (no crash) */
    reset_state();
    run_program("(→A");   /* malformed — STO arrow found but expr error */
    TEST_ASSERT_FALSE_MESSAGE(Prgm_IsRunning(), "sto: syntax error no crash");
    /* A remains 0 since evaluation failed */
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 0.0), "sto: A unchanged on error");

    /* 7. A loop filling a matrix element by element: I*J->[A](I,J) */
    reset_state();
    CalcState_Get()->matrices[0].rows = 2;
    CalcState_Get()->matrices[0].cols = 3;
    run_program("1→I\nLbl R\n1→J\nLbl C\nI*J→[A](I,J)\nIS>(J,3)\nGoto C\nIS>(I,2)\nGoto R");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->matrices[0].data[1][2], 6.0), "sto: [A](2,3)=6");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->matrices[0].data[0][1], 2.0), "sto: [A](1,2)=2");

    /* 8. Store to θ */
    reset_state();
    run_program("5→\xCE\xB8");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars[26], 5.0), "sto: 5→theta");
}

/* -------------------------------------------------------------------------
 * Group 9: General expression lines (4 tests)
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - Expression lines update ans but do not store to any named variable.
 *   - An evaluation error on a line is non-fatal; subsequent lines still execute.
 *   - NOT tested: expression lines that produce matrix results inside a program. */
static void test_general_expr(void)
{
    /* 1. Expression updates ANS */
    reset_state();
    run_program("3+4");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->ans, 7.0), "expr: 3+4=7 in Ans");

    /* 2. Expression using a variable */
    reset_state();
    CalcState_Get()->vars['A' - 'A'] = 10.0;
    run_program("A*2");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->ans, 20.0), "expr: A*2 uses var");

    /* 3. Expression after STO can use ANS */
    reset_state();
    run_program("5→A\nA+3");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->ans, 8.0), "expr: A+3 after sto");

    /* 4. An error stops the program at that line (guidebook p. 1-26) */
    reset_state();
    run_program("1→A\n(+)\n2→B");
    TEST_ASSERT_EQUAL_INT_MESSAGE(CALC_ERR_SYNTAX, s_error.err, "expr: ERROR 06");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, s_error.line, "expr: at line 2");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s_error.slot, "expr: in program 1");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 1.0), "expr: A=1 before error");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['B' - 'A'], 0.0), "expr: stopped, B not set");
    TEST_ASSERT_FALSE(Prgm_IsRunning());

    /* 5. Errors in If, IS>(, Disp and a store stop it too */
    static const struct {
        const char *body;
        CalcError_t err;
    } k_errors[] = {
        {"If 1/0\n1→A", CALC_ERR_DIV_ZERO},
        {"IS>(A,ln 0)\n1→A", CALC_ERR_DOMAIN},
        {"Disp \xE2\x88\x9A(" CALC_SYM_NEG "1)", CALC_ERR_IMAGINARY},
        {"5→[A](9,9)", CALC_ERR_INVALID},
        {"IS>(A)", CALC_ERR_SYNTAX},
    };
    for (size_t i = 0; i < sizeof k_errors / sizeof k_errors[0]; i++) {
        reset_state();
        run_program(k_errors[i].body);
        TEST_ASSERT_EQUAL_INT_MESSAGE(k_errors[i].err, s_error.err, k_errors[i].body);
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, s_error.count, k_errors[i].body);
        TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars[0], 0.0), k_errors[i].body);
    }

    /* 6. A blank line does nothing */
    reset_state();
    run_program("1→A\n\n2→B");
    TEST_ASSERT_EQUAL_INT(0, s_error.count);
    TEST_ASSERT_TRUE(NEAR(CalcState_Get()->vars['B' - 'A'], 2.0));
}

/* -------------------------------------------------------------------------
 * Group 10: Disp (5 tests)
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - Disp "string" places the text in the expression column (left-aligned) with an empty result.
 *   - Disp <var/expr> places the formatted value in the result column.
 *   - Each Disp call increments s_disp.count by exactly 1.
 *   - NOT tested: Disp with matrix result, Disp with no argument.                         */
static void test_disp(void)
{
    /* 1. Disp "string" adds history entry: string in expression (left-aligned) */
    reset_state();
    run_program("Disp \"hello\"");
    TEST_ASSERT_TRUE_MESSAGE(s_disp.count == 1, "disp: s_disp.count=1");
    TEST_ASSERT_TRUE_MESSAGE(strcmp(s_disp.text, "hello") == 0, "disp: expression=hello");
    TEST_ASSERT_TRUE_MESSAGE(s_disp.result[0] == '\0', "disp: result empty");

    /* 2. Disp variable: displays its formatted value */
    reset_state();
    CalcState_Get()->vars['A' - 'A'] = 42.0;
    run_program("Disp A");
    TEST_ASSERT_TRUE_MESSAGE(s_disp.count == 1, "disp: A count=1");
    TEST_ASSERT_TRUE_MESSAGE(strlen(s_disp.result) > 0, "disp: A result not empty");

    /* 3. Disp expression evaluates first */
    reset_state();
    run_program("Disp 2+3");
    TEST_ASSERT_TRUE_MESSAGE(s_disp.count == 1, "disp: expr count=1");

    /* 4. Disp increments s_disp.count for each call */
    reset_state();
    run_program("Disp \"a\"\nDisp \"b\"\nDisp \"c\"");
    TEST_ASSERT_TRUE_MESSAGE(s_disp.count == 3, "disp: three calls = count 3");

    /* 5. Disp string: text in expression row (E1 left-aligned) */
    reset_state();
    run_program("Disp \"test\"");
    TEST_ASSERT_TRUE_MESSAGE(strcmp(s_disp.text, "test") == 0, "disp: quotes stripped to expression");
}

/* -------------------------------------------------------------------------
 * Group 11: Input / Prompt (4 tests)
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - Input suspends execution (Prgm_IsRunning()) and creates a prompt history entry.
 *   - The history entry makes the variable name visible on screen while waiting.
 *   - NOT tested: resume path (Prgm_ContinueAfterInput), Input with a string prompt argument. */
static void test_input_prompt(void)
{
    /* 1. Input suspends execution */
    reset_state();
    run_program("Input A");
    TEST_ASSERT_TRUE_MESSAGE(Prgm_IsRunning(), "input: suspends (RUNNING)");

    /* 2. Input adds a prompt history entry */
    reset_state();
    run_program("Input B");
    TEST_ASSERT_TRUE_MESSAGE(s_disp.count == 1, "input: history entry added");
    /* Expression should contain "B=?" */
    TEST_ASSERT_TRUE_MESSAGE(strstr(s_disp.text, "B") != NULL ||
                                 strstr(s_disp.text, "?") != NULL,
                             "input: prompt in history");
}

/* -------------------------------------------------------------------------
 * Group 12: ClrHome
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - ClrHome empties the screen: no lines, no home-screen entries, recall offset 0.
 *   - A subsequent Disp after ClrHome begins counting from 0 again.
 *   - NOT tested: ClrHome inside a subroutine (affects the same global state as the caller). */
static void test_clrhome(void)
{
    /* 1. ClrHome empties the home screen */
    reset_state();
    CalcHistory_Commit("1+1", "2", false, 0, 0, 0);
    run_program("Disp \"a\"\nClrHome");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s_disp.count, "clrhome: screen cleared");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, CalcHistory_GetScreenCount(), "clrhome: home-screen entries cleared");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, CalcHistory_GetRecallOffset(), "clrhome: recall offset reset");

    /* 2. ClrHome followed by Disp: one line on the screen */
    reset_state();
    run_program("Disp \"a\"\nDisp \"b\"\nClrHome\nDisp \"hi\"");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, s_disp.count, "clrhome: then Disp gives count=1");
    TEST_ASSERT_EQUAL_STRING("hi", s_disp.text);
}

/* -------------------------------------------------------------------------
 * Group 13: Subroutine call (5 tests)
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - prgmID calls the named slot synchronously; the caller resumes on the line after prgmID.
 *   - Subroutine shares the same CalcState_Get()->vars[] namespace as the caller.
 *   - An unknown prgmID is a no-op — caller continues with the next line (no crash).
 *   - NOT tested: subroutine that calls itself (self-recursion, only tested via overflow in Group 17). */
static void test_subroutine(void)
{
    /* Set up slot 1 as a subroutine (ID "2" per Prgm_SlotId) */

    /* 1. Subroutine body executes: sets a variable */
    reset_state();
    Prgm_SetName(1, "S");
    Prgm_SetBody(1, "7→B");
    run_program("prgm2\n9→C");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['B' - 'A'], 7.0), "call: sub sets B=7");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['C' - 'A'], 9.0), "call: continues after return");

    /* 2. Caller resumes after subroutine finishes */
    reset_state();
    Prgm_SetName(1, "S");
    Prgm_SetBody(1, "1→B");
    run_program("5→A\nprgm2\nA+B→C");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['C' - 'A'], 6.0), "call: A+B=6 after sub");

    /* 3. Calling an empty slot runs an empty program, then continues */
    reset_state();
    run_program("1→A\nprgmZ\n2→B");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s_error.count, "call: empty slot is no error");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['B' - 'A'], 2.0), "call: continues after empty program");

    /* 4. Subroutine with computation */
    reset_state();
    Prgm_SetName(1, "S");
    Prgm_SetBody(1, "A*2→A");
    CalcState_Get()->vars['A' - 'A'] = 3.0;
    run_program("prgm2");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 6.0), "call: sub doubles A");
}

/* -------------------------------------------------------------------------
 * Group 14: Complex programs (8 tests)
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - A Goto-based counted loop produces a deterministic result (2^8=256 verified).
 *   - NOT tested: programs mixing If, Goto, and subroutine calls simultaneously.          */
static void test_complex_programs(void)
{
    /* 1. Goto-based loop: compute 2^8=256 */
    reset_state();
    run_program(
        "1→R\n0→I\n"
        "Lbl L\n"
        "If I=8\nGoto E\n"
        "R*2→R\n"
        "I+1→I\n"
        "Goto L\n"
        "Lbl E");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['R' - 'A'], 256.0), "complex: 2^8=256 goto loop");
}

/* -------------------------------------------------------------------------
 * Group 15: Empty body — T19 (run an empty/body-only slot)
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - An empty or newline-only body runs to completion: mode=NORMAL, s_disp.count=0.
 *   - A slot with no user name still executes when addressed by slot index via Prgm_RunStart.
 *   - NOT tested: body containing only whitespace characters other than '\n'.              */
static void test_empty_body(void)
{
    /* 1. Completely empty body — program completes, mode NORMAL, no history */
    reset_state();
    run_program("");
    TEST_ASSERT_FALSE_MESSAGE(Prgm_IsRunning(), "empty: mode NORMAL");
    TEST_ASSERT_TRUE_MESSAGE(s_disp.count == 0, "empty: no history");

    /* 2. Newline-only body (blank lines) — same as empty */
    reset_state();
    run_program("\n\n");
    TEST_ASSERT_FALSE_MESSAGE(Prgm_IsRunning(), "empty-nl: mode NORMAL");
    TEST_ASSERT_TRUE_MESSAGE(s_disp.count == 0, "empty-nl: no history");

    /* 3. Slot with body but no user name still executes via Prgm_RunStart */
    reset_state();
    /* names[0] stays empty (not set by run_program helper) */
    Prgm_SetBody(0, "5→A");
    Prgm_RunStart(0);
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 5.0), "no-name: body runs via index");
}

/* -------------------------------------------------------------------------
 * Group 16: Prgm_LookupSlot — T35 / T35b (prgmNAME execution model)
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - Resolution order: user name match → canonical ID match; name match wins a collision.
 *   - Canonical IDs: '1'..'9' → slots 0..8; '0' → slot 9; 'A'..'Z' → slots 10+.
 *   - Unknown name or empty string returns -1.
 *   - NOT tested: slots with duplicate user names (first match wins by insertion order).   */
static void test_lookup_slot(void)
{
    reset_state();
    Prgm_SetName(0, "HELLO");
    Prgm_SetName(9, "ZERO");
    Prgm_SetName(10, "ALPHA");

    /* 1. Lookup by user name */
    TEST_ASSERT_TRUE_MESSAGE(Prgm_LookupSlot("HELLO") == 0, "lookup: name HELLO → 0");

    /* 2. Canonical ID "1" -> slot 0 (TI-81: digit 1 = first slot) */
    TEST_ASSERT_TRUE_MESSAGE(Prgm_LookupSlot("1") == 0, "lookup: id '1' → 0");

    /* 3. Canonical ID "0" -> slot 9 (TI-81: digit 0 = tenth slot) */
    TEST_ASSERT_TRUE_MESSAGE(Prgm_LookupSlot("0") == 9, "lookup: id '0' → 9");

    /* 4. Canonical ID "A" -> slot 10 */
    TEST_ASSERT_TRUE_MESSAGE(Prgm_LookupSlot("A") == 10, "lookup: id 'A' → 10");

    /* 5. User name "ZERO" resolves to slot 9 (name match beats ID match) */
    TEST_ASSERT_TRUE_MESSAGE(Prgm_LookupSlot("ZERO") == 9, "lookup: name ZERO → 9");

    /* 6. Non-existent name -> -1 */
    TEST_ASSERT_TRUE_MESSAGE(Prgm_LookupSlot("NOEXIST") == -1, "lookup: unknown → -1");

    /* 7. Empty string -> -1 */
    TEST_ASSERT_TRUE_MESSAGE(Prgm_LookupSlot("") == -1, "lookup: empty → -1");

    /* 8. "T" matches slot 29 (the T letter slot, A-Z range) before theta(36);
     * theta's ASCII representation "T" collides with the T slot — first match wins */
    TEST_ASSERT_TRUE_MESSAGE(Prgm_LookupSlot("T") == 29, "lookup: id 'T' → 29 (T-letter slot before theta)");
}

/* -------------------------------------------------------------------------
 * Group 17: Two-level nested subroutine — T34
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - Two-level chains execute depth-first: innermost runs first, then mid, then main.
 *   - Calls nest 10 deep; the 11th is ERROR 15 (guidebook p. B-5).            */
static void test_nested_subroutine(void)
{
    /* 1. Two-level chain: main(0) -> mid(1) -> deep(2), all auto-return */
    reset_state();
    Prgm_SetName(1, "MID");
    Prgm_SetName(2, "DEEP");
    Prgm_SetBody(1, "prgm3\n2→B");
    Prgm_SetBody(2, "1→A");
    run_program("prgm2\n3→C");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 1.0), "2-deep: A=1 from innermost");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['B' - 'A'], 2.0), "2-deep: B=2 from mid");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['C' - 'A'], 3.0), "2-deep: C=3 from main");

    /* 2. Ten nested calls run; an eleventh is ERROR 15. Program n+1 (slot n)
     * calls program n+2, down to slot 10, which stores 1 to E. */
    char body[16], name[12];   /* name: room for any slot number (GCC's -Wformat-truncation) */
    for (uint8_t depth = 10; depth <= 11; depth++) {
        reset_state();
        for (uint8_t slot = 1; slot <= depth; slot++) {
            snprintf(name, sizeof name, "S%u", (unsigned)slot);
            Prgm_SlotId((uint8_t)(slot + 1), body + 4);
            memcpy(body, "prgm", 4);
            Prgm_SetName(slot, name);
            Prgm_SetBody(slot, slot == depth ? "1→E" : body);
        }
        Prgm_SlotId(1, body + 4);
        run_program(body);                      /* program 1 calls slot 1 */
        if (depth == 10) {
            TEST_ASSERT_EQUAL_INT_MESSAGE(0, s_error.count, "10 deep: no error");
            TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['E' - 'A'], 1.0), "10 deep: innermost ran");
        } else {
            TEST_ASSERT_EQUAL_INT_MESSAGE(CALC_ERR_PRGM_NESTING, s_error.err, "11 deep: ERROR 15");
            TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['E' - 'A'], 0.0), "11 deep: innermost not run");
        }
    }
}

/* -------------------------------------------------------------------------
 * ON: a break (guidebook p. 8-7)
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - ON during a running program stops it before its next line: ERROR 13.
 *   - ON while it waits at Pause stops it the same way.                     */
static void test_break(void)
{
    /* An endless loop, broken after its third Disp */
    reset_state();
    s_break_after = 3;
    run_program("Lbl A\nDisp 1\nGoto A");
    TEST_ASSERT_EQUAL_INT(CALC_ERR_BREAK, s_error.err);
    TEST_ASSERT_EQUAL_INT(3, s_disp.count);
    TEST_ASSERT_FALSE(Prgm_IsRunning());

    /* Waiting at Pause */
    reset_state();
    run_program("Pause\n1→A");
    TEST_ASSERT_TRUE(Prgm_IsWaitingInput());
    Prgm_Break();
    TEST_ASSERT_EQUAL_INT(CALC_ERR_BREAK, s_error.err);
    TEST_ASSERT_FALSE(Prgm_IsWaitingInput());
    TEST_ASSERT_TRUE(NEAR(CalcState_Get()->vars[0], 0.0));

    /* The next run starts clean */
    reset_state();
    run_program("2→A");
    TEST_ASSERT_EQUAL_INT(0, s_error.count);
    TEST_ASSERT_TRUE(NEAR(CalcState_Get()->vars[0], 2.0));
}

/* -------------------------------------------------------------------------
 * Group 18: End command (6 tests) — guidebook p. 8-11
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - End at top level terminates the program (equivalent to Stop); mode=NORMAL.
 *   - End inside a subroutine returns control to the caller (equivalent to Return).
 *   - End in a nested subroutine returns exactly one level; the caller continues normally.
 *   - NOT tested: End in a Goto-only program where End is never reached.                  */
static void test_end_command(void)
{
    /* 1. End in top-level terminates (like Stop) */
    reset_state();
    run_program("5→A\nEnd\n9→A");
    TEST_ASSERT_FALSE_MESSAGE(Prgm_IsRunning(), "end-top: mode NORMAL");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 5.0), "end-top: lines after End not run");

    /* 2. End at very end of top-level program — normal completion */
    reset_state();
    run_program("3→A\nEnd");
    TEST_ASSERT_FALSE_MESSAGE(Prgm_IsRunning(), "end-top-last: mode NORMAL");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 3.0), "end-top-last: A=3");

    /* 3. End in subroutine returns control to caller — caller resumes */
    reset_state();
    Prgm_SetName(1, "S");
    Prgm_SetBody(1, "7→B\nEnd\n99→B");
    run_program("prgm2\n9→C");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['B' - 'A'], 7.0), "end-sub: B=7, lines after End not run");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['C' - 'A'], 9.0), "end-sub: caller resumes, C=9");

    /* 4. End mid-subroutine: caller's subsequent lines all still execute */
    reset_state();
    Prgm_SetName(1, "S");
    Prgm_SetBody(1, "1→A\nEnd\n2→A");
    run_program("prgm2\n3→B\n4→C");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 1.0), "end-mid-sub: A=1, not overwritten");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['B' - 'A'], 3.0), "end-mid-sub: B=3 from caller");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['C' - 'A'], 4.0), "end-mid-sub: C=4 from caller");

    /* 5. End in nested subroutine returns one level (not all the way) */
    reset_state();
    Prgm_SetName(1, "MID");
    Prgm_SetName(2, "DEEP");
    Prgm_SetBody(1, "prgm3\n2→B");
    Prgm_SetBody(2, "1→A\nEnd\n9→A");
    run_program("prgm2\n3→C");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 1.0), "end-nested: deep End set A=1");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['B' - 'A'], 2.0), "end-nested: mid resumes, B=2");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['C' - 'A'], 3.0), "end-nested: main resumes, C=3");
}

/* -------------------------------------------------------------------------
 * main
 * ---------------------------------------------------------------------- */

/* -------------------------------------------------------------------------
 * Group 14: PRGM MODE commands — NUMBER tab (8 tests)
 * Tests the Norm/Sci/Eng/Fix/Float/Rad/Deg command handlers via a running
 * program.
 * ---------------------------------------------------------------------- */

/* Invariants:
 *   - Norm/Sci/Eng/Float/Fix N set notation and decimal modes; changes persist to subsequent lines.
 *   - Rad/Deg set CalcState_Get()->degrees; this affects trig evaluation in subsequent expression lines.
 *   - Fix with a non-digit argument is a no-op (mode unchanged).
 *   - The GRAPH tab commands are in test_prgm_graph_mode_cmds. */
static void test_prgm_mode_cmds(void)
{
    /* 1. Norm sets notation mode to 0 */
    reset_state();
    (CalcState_Get()->notation = (uint8_t)(2)); /* start with Eng */
    run_program("Norm");
    TEST_ASSERT_TRUE_MESSAGE(CalcState_Get()->notation == 0, "Norm: notation mode = 0");
    TEST_ASSERT_FALSE_MESSAGE(Prgm_IsRunning(), "Norm: program completes");

    /* 2. Sci sets notation mode to 1 */
    reset_state();
    run_program("Sci");
    TEST_ASSERT_TRUE_MESSAGE(CalcState_Get()->notation == 1, "Sci: notation mode = 1");

    /* 3. Eng sets notation mode to 2 */
    reset_state();
    run_program("Eng");
    TEST_ASSERT_TRUE_MESSAGE(CalcState_Get()->notation == 2, "Eng: notation mode = 2");

    /* 4. Float sets decimal mode to 0 */
    reset_state();
    (CalcState_Get()->decimal_mode = (uint8_t)(5)); /* start with Fix 4 */
    run_program("Float");
    TEST_ASSERT_TRUE_MESSAGE(CalcState_Get()->decimal_mode == 0, "Float: decimal mode = 0");

    /* 5. Fix 0 sets decimal mode to 1 */
    reset_state();
    run_program("Fix 0");
    TEST_ASSERT_TRUE_MESSAGE(CalcState_Get()->decimal_mode == 1, "Fix 0: decimal mode = 1");

    /* 6. Fix 9 sets decimal mode to 10 */
    reset_state();
    run_program("Fix 9");
    TEST_ASSERT_TRUE_MESSAGE(CalcState_Get()->decimal_mode == 10, "Fix 9: decimal mode = 10");

    /* 7. Rad clears CalcState_Get()->degrees */
    reset_state();
    CalcState_Get()->degrees = true;
    run_program("Rad");
    TEST_ASSERT_TRUE_MESSAGE(CalcState_Get()->degrees == false, "Rad: degrees = false");

    /* 8. Deg sets CalcState_Get()->degrees */
    reset_state();
    CalcState_Get()->degrees = false;
    run_program("Deg");
    TEST_ASSERT_TRUE_MESSAGE(CalcState_Get()->degrees == true, "Deg: degrees = true");

    /* 9. Notation/angle changes persist to subsequent expression evaluation */
    reset_state();
    run_program("Sci\n2→A");
    TEST_ASSERT_TRUE_MESSAGE(CalcState_Get()->notation == 1, "Sci+expr: notation still Sci");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['A' - 'A'], 2.0), "Sci+expr: A=2");

    /* 10. Fix with invalid arg is a no-op */
    reset_state();
    CalcState_Get()->decimal_mode = 3;
    run_program("Fix X"); /* 'X' is not a digit */
    TEST_ASSERT_TRUE_MESSAGE(CalcState_Get()->decimal_mode == 3, "Fix X: mode unchanged");
}

void setUp(void)
{
}

void tearDown(void) {}

/* PRGM MODE, GRAPH tab (guidebook p. 8-18): each command sends its setting
 * out through graph_mode, and touches nothing else. */
static void test_prgm_graph_mode_cmds(void)
{
    static const struct {
        const char        *line;
        PrgmGraphSetting_t setting;
        int                on;
    } cases[] = {
        {"Function", PRGM_GRAPH_PARAM, 0},
        {"Param", PRGM_GRAPH_PARAM, 1},
        {"Connected", PRGM_GRAPH_CONNECTED, 1},
        {"Dot", PRGM_GRAPH_CONNECTED, 0},
        {"Sequence", PRGM_GRAPH_SEQUENTIAL, 1},
        {"Simul", PRGM_GRAPH_SEQUENTIAL, 0},
        {"Grid Off", PRGM_GRAPH_GRID, 0},
        {"Grid On", PRGM_GRAPH_GRID, 1},
        {"Rect", PRGM_GRAPH_POLAR, 0},
        {"Polar", PRGM_GRAPH_POLAR, 1},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        reset_state();
        run_program(cases[i].line);
        for (int g = 0; g <= PRGM_GRAPH_POLAR; g++) {
            int expect = (g == (int)cases[i].setting) ? cases[i].on : -1;
            TEST_ASSERT_EQUAL_INT_MESSAGE(expect, s_graph[g], cases[i].line);
        }
        TEST_ASSERT_FALSE_MESSAGE(Prgm_IsRunning(), cases[i].line);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, s_error.count, cases[i].line);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_goto_lbl);
    RUN_TEST(test_if_single);
    RUN_TEST(test_is_ds);
    RUN_TEST(test_stop_pause_return);
    RUN_TEST(test_sto);
    RUN_TEST(test_general_expr);
    RUN_TEST(test_disp);
    RUN_TEST(test_input_prompt);
    RUN_TEST(test_clrhome);
    RUN_TEST(test_subroutine);
    RUN_TEST(test_complex_programs);
    RUN_TEST(test_empty_body);
    RUN_TEST(test_lookup_slot);
    RUN_TEST(test_nested_subroutine);
    RUN_TEST(test_end_command);
    RUN_TEST(test_break);
    RUN_TEST(test_prgm_mode_cmds);
    RUN_TEST(test_prgm_graph_mode_cmds);
    return UNITY_END();
}
