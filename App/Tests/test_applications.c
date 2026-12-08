/**
 * @file    test_applications.c
 * @brief   Guidebook chapter 9 key by key on the whole calculator: the
 *          applications worked from the Home screen (p. 9-2, 9-3, 9-6, 9-8)
 *          and the five programs (p. 9-12 to 9-20), each typed into the
 *          program editor as the book lists it, then run with the book's
 *          inputs. The applications already pinned elsewhere are noted in
 *          docs/TESTING.md (p. 9-4, 9-5, 9-7, 9-10, 9-11).
 */

#include "unity.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui_test.h"
#include "graph_probe.h"
#include "calc_state.h"
#include "calc_store.h"
#include "ui_stat.h"
#include "calc_engine.h"
#include "expr_editor.h"
#include "graph.h"
#include "prgm_exec.h"
#include "ui_error.h"

#define STO    CALC_STORE_ARROW
#define SUB1   "\xE2\x82\x81"
#define SUB2   "\xE2\x82\x82"
#define LTE    "\xE2\x89\xA4"
#define PI_SYM "\xCF\x80"

void setUp(void) {}
void tearDown(void) {}

static double *var(char c) { return &CalcState_Get()->vars[c - 'A']; }

static void start(void)
{
    UiTest_Start();
    GraphProbe_Reset();
    for (uint8_t i = 0; i < PRGM_MAX_PROGRAMS; i++)
        Prgm_ClearSlot(i);
}

/* Y=, the cursor on Y1: the screen keeps the row it was last on. */
#define YEQ "Y= UP UP UP "

static bool screen_has(const char *text) { return strstr(UiTest_ScreenText(), text) != NULL; }

static void assert_screen_has(const char *text, const char *what)
{
    char msg[160];
    snprintf(msg, sizeof msg, "%s: \"%s\" on the screen", what, text);
    TEST_ASSERT_TRUE_MESSAGE(screen_has(text), msg);
}

/* Keys by name, as UiTest_Press, and two shorthands for letters:
 * "@AB" presses ALPHA before each letter; "#AB" types the letters with no
 * ALPHA (in alpha-lock, or the one letter after STO). '_' is a space. */
static void keys(const char *spec)
{
    char buf[512];
    snprintf(buf, sizeof buf, "%s", spec);
    for (char *tok = strtok(buf, " "); tok; tok = strtok(NULL, " ")) {
        if ((tok[0] == '@' || tok[0] == '#') && tok[1]) {
            for (const char *c = tok + 1; *c; c++) {
                char one[2] = {*c == '_' ? ' ' : *c, 0};
                if (tok[0] == '@') UiTest_Press("ALPHA");
                UiTest_PressAlphaKeys(one);
            }
        } else {
            UiTest_Press(tok);
        }
    }
}

/* Type a program into Prgm<n> (EDIT key @p n), titled @p title, a line per
 * entry of @p lines, ENTER between them; then 2nd QUIT. */
static void enter_program(const char *n, const char *title, const char *const *lines, size_t count)
{
    char k[32];
    snprintf(k, sizeof k, "PRGM RIGHT %s", n);
    UiTest_Press(k);
    UiTest_PressAlphaKeys(title);
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_INT(MODE_PRGM_EDITOR, UiTest_Mode());
    for (size_t i = 0; i < count; i++) {
        if (i) UiTest_Press("ENTER");
        keys(lines[i]);
    }
    UiTest_Press("2nd CLEAR");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
}

/* The program's text is the book's listing, line for line. */
static void assert_listing(int slot, const char *const *want, size_t count)
{
    char text[600] = "";
    for (size_t i = 0; i < count; i++) {
        if (i) strcat(text, "\n");
        strcat(text, want[i]);
    }
    TEST_ASSERT_EQUAL_STRING_MESSAGE(text, Prgm_GetBody((uint8_t)slot), "the listing");
}

/* Run Prgm<n> from a blank Home line: PRGM, the program, ENTER (p. 8-7). */
static void run(const char *n)
{
    char k[32];
    snprintf(k, sizeof k, "CLEAR PRGM %s ENTER", n);
    UiTest_Press(k);
}

/* Answer an Input prompt: the number, then ENTER. */
static void answer(const char *number)
{
    keys(number);
    UiTest_Press("ENTER");
}

/* ---- Solving a system of linear equations (p. 9-2) ---------------------------- */

static void type_matrix(const char *rows, const char *cols, const char *const *v, int n)
{
    keys(rows);
    UiTest_Press("ENTER");
    keys(cols);
    UiTest_Press("ENTER");
    for (int i = 0; i < n; i++) {
        keys(v[i]);
        UiTest_Press("ENTER");
    }
}

/* [A] 4x4 and [C] 4x1 typed on the edit screens; [A]⁻¹[C] gives
 * x = 10, y = 15, z = 8, w = 14, shown as a column matrix. */
static void test_linear_system(void)
{
    static const char *const a[16] = {"1", "0", "(-) 1", "(-) 2", "8", "1", "(-) 6", "2",
                                      "(-) 3", "4", "1", "0", "2", "2", "0", "(-) 3"};
    static const char *const c[4]  = {"(-) 2 6", "7 5", "3 8", "8"};
    start();
    UiTest_Press("MATRX RIGHT 1");
    type_matrix("4", "4", a, 16);
    UiTest_Press("MATRX RIGHT 3");
    type_matrix("4", "1", c, 4);
    UiTest_Press("2nd CLEAR CLEAR 2nd 1 x^-1 2nd 3 ENTER");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    const CalcMatrix_t *ans     = &CalcState_Get()->matrices[CALC_MATRIX_ANS];
    static const double want[4] = {10, 15, 8, 14};
    TEST_ASSERT_EQUAL_INT(4, ans->rows);
    TEST_ASSERT_EQUAL_INT(1, ans->cols);
    for (int i = 0; i < 4; i++)
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, want[i], ans->data[i][0]);
    assert_screen_has("[10]", "x");
    assert_screen_has("[15]", "y");
    assert_screen_has("[8 ]", "z");
    assert_screen_has("[14]", "w");
}

/* ---- Program: Numerical Solve Routine (p. 9-12) --------------------------------- */

static const char *const k_newton_keys[] = {
    "( VARS LEFT 2 - VARS LEFT 1 ) / 1 0 0 STO #D",
    "1 STO #I",
    "PRGM 1 1",
    "X|T - 2nd VARS 1 / MATH 8 2nd VARS 1 ALPHA . @D ) STO #R",
    "PRGM 3 2nd x^-1 ( X|T - @R ) 2nd MATH 6 2nd x^-1 ( X|T / 1 EE 1 0 )",
    "PRGM 2 2",
    "@R STO #X",
    "@I + 1 STO #I",
    "PRGM 2 1",
    "PRGM 1 2",
    "PRGM RIGHT 1 2nd ALPHA #\"ROOT ALPHA 2nd MATH 1 @\"",
    "PRGM RIGHT 1 @R",
    "PRGM RIGHT 1 2nd ALPHA #\"ITER ALPHA 2nd MATH 1 @\"",
    "PRGM RIGHT 1 @I",
};

static const char *const k_newton[] = {
    "(Xmax-Xmin)/100" STO "D",
    "1" STO "I",
    "Lbl 1",
    "X-Y" SUB1 "/NDeriv(Y" SUB1 ",D)" STO "R",
    "If abs (X-R)" LTE "abs (X/1" CALC_SYM_EE "10)",
    "Goto 2",
    "R" STO "X",
    "I+1" STO "I",
    "Goto 1",
    "Lbl 2",
    "Disp \"ROOT=\"",
    "Disp R",
    "Disp \"ITER=\"",
    "Disp I",
};

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

/* Newton-Raphson on e^X-3X from a TRACE estimate of each root: .6190612867
 * and 1.512134552. */
static void test_newton(void)
{
    start();
    enter_program("1", "NEWTON", k_newton_keys, COUNT(k_newton_keys));
    assert_listing(0, k_newton, COUNT(k_newton));

    UiTest_Press(YEQ "CLEAR 2nd LN X|T - 3 X|T ZOOM 6 TRACE");
    for (int i = 0; i < 10; i++)
        UiTest_Press("RIGHT");   /* near the first root */
    UiTest_Press("2nd CLEAR");
    run("1");
    assert_screen_has("ROOT=", "the first root");
    assert_screen_has(".6190612867", "the first root");
    assert_screen_has("ITER=", "the first root");

    UiTest_Press("TRACE");
    for (int i = 0; i < 23; i++)
        UiTest_Press("RIGHT");   /* near the other */
    UiTest_Press("2nd CLEAR");
    UiTest_Press("ENTER");   /* ENTER on a blank line runs it again */
    assert_screen_has("1.512134552", "the other root");
}

/* ---- Program: Numerical Integration (p. 9-14) ------------------------------------- */

static const char *const k_simpson_keys[] = {
    "2nd VARS LEFT 1",
    "PRGM RIGHT 1 2nd ALPHA #\"LOWER_LIMIT\" ALPHA",
    "PRGM RIGHT 2 @A",
    "PRGM RIGHT 1 2nd ALPHA #\"UPPER_LIMIT\" ALPHA",
    "PRGM RIGHT 2 @B",
    "PRGM RIGHT 1 2nd ALPHA #\"N_DIVISIONS\" ALPHA",
    "PRGM RIGHT 2 @D",
    "0 STO #S",
    "( @B - @A ) / 2 @D STO #W",
    "1 STO #J",
    "PRGM 1 1",
    "@A + 2 ( @J - 1 ) @W STO #L",
    "@A + 2 @J @W STO #R",
    "( @L + @R ) / 2 STO #M",
    "@L STO #X",
    "2nd VARS 1 STO #L",
    "@M STO #X",
    "2nd VARS 1 STO #M",
    "@R STO #X",
    "2nd VARS 1 STO #R",
    "@W ( @L + 4 @M + @R ) / 3 + @S STO #S",
    "PRGM 4 @J ALPHA . @D )",
    "PRGM 2 1",
    "PRGM RIGHT 1 2nd ALPHA #\"AREA ALPHA 2nd MATH 1 @\"",
    "PRGM RIGHT 1 @S",
};

static const char *const k_simpson[] = {
    "All-Off",
    "Disp \"LOWER LIMIT\"",
    "Input A",
    "Disp \"UPPER LIMIT\"",
    "Input B",
    "Disp \"N DIVISIONS\"",
    "Input D",
    "0" STO "S",
    "(B-A)/2D" STO "W",
    "1" STO "J",
    "Lbl 1",
    "A+2(J-1)W" STO "L",
    "A+2JW" STO "R",
    "(L+R)/2" STO "M",
    "L" STO "X",
    "Y" SUB1 STO "L",
    "M" STO "X",
    "Y" SUB1 STO "M",
    "R" STO "X",
    "Y" SUB1 STO "R",
    "W(L+4M+R)/3+S" STO "S",
    "IS>(J,D)",
    "Goto 1",
    "Disp \"AREA=\"",
    "Disp S",
};

static double f_simpson(double x) { return 6 - 6 * pow(x, 5); }
static double f_zero(double x)
{
    (void)x;
    return 0;
}

/* Simpson's rule for 6-6X^5 from 0 to 1 in 32 divisions: 4.999999881 (the
 * rule's own error, -2/2^24, not rounding). Then Shade(0,Y1,1,A,B). */
static void test_simpson(void)
{
    start();
    enter_program("2", "SIMPSON", k_simpson_keys, COUNT(k_simpson_keys));
    assert_listing(1, k_simpson, COUNT(k_simpson));

    UiTest_Press(YEQ "CLEAR 6 - 6 X|T ^ 5");
    UiTest_Press("RANGE (-) 1 ENTER 2 ENTER 1 ENTER (-) 1 0 ENTER 1 0 ENTER 1 ENTER 1 ENTER 2nd CLEAR");
    run("2");
    assert_screen_has("LOWER LIMIT", "the first prompt");
    answer("0");
    answer("1");
    answer("3 2");
    assert_screen_has("AREA=", "the result");
    assert_screen_has("4.999999881", "the result");
    TEST_ASSERT_FALSE_MESSAGE(Graph_GetState()->enabled[0], "All-Off turned Y1 off");

    keys("CLEAR 2nd PRGM 7 0 ALPHA . 2nd VARS 1 ALPHA . 1 ALPHA . @A ALPHA . @B ) ENTER");
    GraphProbe_Begin();
    GraphProbe_ExpectShade(f_zero, f_simpson, 1, 0, 1, GRAPH_PROBE_SHADE);
    GraphProbe_Verify("Shade(0,Y1,1,A,B) (p. 9-15)");
}

/* ---- Program: Building a Table of Function Values (p. 9-16) -------------------------- */

static const char *const k_functbl_keys[] = {
    "PRGM RIGHT 1 2nd ALPHA #\"XMIN\" ALPHA",
    "PRGM RIGHT 2 VARS LEFT 1",
    "PRGM RIGHT 1 2nd ALPHA #\"XMAX\" ALPHA",
    "PRGM RIGHT 2 VARS LEFT 2",
    "PRGM RIGHT 1 2nd ALPHA #\"N_POINTS\" ALPHA",
    "PRGM RIGHT 2 @N",
    "PRGM RIGHT 4",
    "PRGM 6",
    "MODE 4 2",
    "2nd MATRX LEFT 2",
    "1 STO VARS LEFT LEFT 1",
    "2 STO VARS LEFT LEFT 2",
    "1 STO #I",
    "( VARS LEFT 2 - VARS LEFT 1 ) / ( @N - 1 ) STO #S",
    "VARS LEFT 1 STO #X",
    "PRGM 1 1",
    "X|T STO 2nd 0 @I )",
    "2nd VARS 1 STO 2nd . @I )",
    "X|T STO 2nd 1 ( 1 ALPHA . 1 )",
    "2nd VARS 1 STO 2nd 1 ( 1 ALPHA . 2 )",
    "PRGM RIGHT 1 2nd 1",
    "PRGM 6",
    "X|T + @S STO #X",
    "PRGM 4 @I ALPHA . @N )",
    "PRGM 2 1",
    "",
};

static const char *const k_functbl[] = {
    "Disp \"XMIN\"",
    "Input Xmin",
    "Disp \"XMAX\"",
    "Input Xmax",
    "Disp \"N POINTS\"",
    "Input N",
    "DispGraph",
    "Pause",
    "Fix 2",
    "ClrStat",
    "1" STO "Arow",
    "2" STO "Acol",
    "1" STO "I",
    "(Xmax-Xmin)/(N-1)" STO "S",
    "Xmin" STO "X",
    "Lbl 1",
    "X" STO "{x}(I)",
    "Y" SUB1 STO "{y}(I)",
    "X" STO "[A](1,1)",
    "Y" SUB1 STO "[A](1,2)",
    "Disp [A]",
    "Pause",
    "X+S" STO "X",
    "IS>(I,N)",
    "Goto 1",
    "",
};

/* Y = 4-X² from -10 to 10 in 21 points: each shown as a 1x2 matrix, all
 * stored as STAT data. */
static void test_function_table(void)
{
    start();
    enter_program("3", "FUNCTBL", k_functbl_keys, COUNT(k_functbl_keys));
    assert_listing(2, k_functbl, COUNT(k_functbl));

    UiTest_Press(YEQ "CLEAR 4 - X|T x^2 2nd CLEAR");
    run("3");
    answer("(-) 1 0");
    answer("1 0");
    answer("2 1");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_PRGM_RUNNING, UiTest_Mode(), "DispGraph, Pause");
    UiTest_Press("ENTER");
    assert_screen_has("[" CALC_SYM_NEG "10.00 " CALC_SYM_NEG "96.00]", "the first point");
    for (int i = 0; i < 21; i++)
        UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());

    const StatData_t *d = Stat_GetData();
    TEST_ASSERT_EQUAL_UINT8(21, d->list_len);
    for (int i = 0; i < 21; i++) {
        double x = -10 + i;
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, x, d->list_x[i]);
        TEST_ASSERT_DOUBLE_WITHIN(1e-9, 4 - x * x, d->list_y[i]);
    }
}

/* ---- Program: Plotting the Derivative (p. 9-18) ----------------------------------------- */

static const char *const k_tangent_keys[] = {
    "2nd PRGM 1",
    "PRGM RIGHT 4",
    "PRGM 6",
    "PRGM RIGHT 1 2nd ALPHA #\"N_POINTS\" ALPHA",
    "PRGM RIGHT 2 @N",
    "( VARS LEFT 2 - VARS LEFT 1 ) / @N STO #S",
    "VARS LEFT 1 + @S / 2 STO #X",
    "( VARS LEFT 2 - VARS LEFT 1 ) / 1 0 0 STO #E",
    "PRGM 1 1",
    "MATH 8 2nd VARS 1 ALPHA . @E ) STO #M",
    "2nd PRGM 3 X|T ALPHA . @M )",
    "2nd VARS 1 STO #Y",
    "X|T - 1 0 @E STO #A",
    "@Y - 1 0 @E @M STO #B",
    "X|T + 1 0 @E STO #C",
    "@Y + 1 0 @E @M STO #D",
    "2nd PRGM 2 @A ALPHA . @B ALPHA . @C ALPHA . @D )",
    "PRGM 6",
    "X|T + @S STO #X",
    "PRGM 3 X|T 2nd MATH 5 VARS LEFT 2",
    "PRGM 2 1",
    "PRGM RIGHT 1 2nd ALPHA #\"END\" ALPHA",
};

static const char *const k_tangent[] = {
    "ClrDraw",
    "DispGraph",
    "Pause",
    "Disp \"N POINTS\"",
    "Input N",
    "(Xmax-Xmin)/N" STO "S",
    "Xmin+S/2" STO "X",
    "(Xmax-Xmin)/100" STO "E",
    "Lbl 1",
    "NDeriv(Y" SUB1 ",E)" STO "M",
    "PT-On(X,M)",
    "Y" SUB1 STO "Y",
    "X-10E" STO "A",
    "Y-10EM" STO "B",
    "X+10E" STO "C",
    "Y+10EM" STO "D",
    "Line(A,B,C,D)",
    "Pause",
    "X+S" STO "X",
    "If X<Xmax",
    "Goto 1",
    "Disp \"END\"",
};

static double f_sin2(double x) { return sin(x) + 2; }

/* sin X+2 in 20 points: at each, the tangent line and a dot at the slope,
 * which trace cos X. */
static void test_tangent(void)
{
    start();
    enter_program("4", "TANGENT", k_tangent_keys, COUNT(k_tangent_keys));
    assert_listing(3, k_tangent, COUNT(k_tangent));

    UiTest_Press(YEQ "CLEAR SIN X|T + 2");
    UiTest_Press("RANGE (-) 6 ENTER 6 ENTER 1 ENTER (-) 2 ENTER 4 ENTER 1 ENTER 1 ENTER 2nd CLEAR");
    run("4");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_PRGM_RUNNING, UiTest_Mode(), "DispGraph, Pause");
    UiTest_Press("ENTER");
    answer("2 0");
    for (int i = 0; i < 20; i++)
        UiTest_Press("ENTER");
    assert_screen_has("END", "the end");

    UiTest_Press("GRAPH");
    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_sin2);
    double s = 12.0 / 20, e = 12.0 / 100, x = -6 + s / 2;
    for (int i = 0; i < 20; i++, x += s) {   /* the slope as NDeriv takes it */
        double y = f_sin2(x), m = (f_sin2(x + e) - f_sin2(x - e)) / (2 * e);
        GraphProbe_ExpectPoint(x, m, 0xFFFFu);
        GraphProbe_ExpectLine(x - 10 * e, y - 10 * e * m, x + 10 * e, y + 10 * e * m, 0xFFFFu);
    }
    GraphProbe_Verify("tangents and slopes (p. 9-19)");
}

/* ---- Program: Guess the Coefficients (p. 9-20) -------------------------------------------- */

static const char *const k_guess_keys[] = {
    "MODE 6",
    "@\" @A SIN @B X|T @\" STO 2nd VARS 1",
    "MATH RIGHT 2 1 0 MATH LEFT 1 + 1 STO #A",
    "MATH RIGHT 2 1 0 MATH LEFT 1 + 1 STO #B",
    "@\" @C SIN @D X|T @\" STO 2nd VARS 2",
    "0 STO #C",
    "0 STO #D",
    "(-) 2 2nd ^ STO VARS LEFT 1",
    "2 2nd ^ STO VARS LEFT 2",
    "(-) 1 0 STO VARS LEFT 4",
    "1 0 STO VARS LEFT 5",
    "2nd ^ / 2 STO VARS LEFT 3",
    "PRGM RIGHT 4",
};

static const char *const k_guess[] = {
    "Rad",
    "\"Asin BX\"" STO "Y" SUB1,
    "IPart 10Rand+1" STO "A",
    "IPart 10Rand+1" STO "B",
    "\"Csin DX\"" STO "Y" SUB2,
    "0" STO "C",
    "0" STO "D",
    CALC_SYM_NEG "2" PI_SYM STO "Xmin",
    "2" PI_SYM STO "Xmax",
    CALC_SYM_NEG "10" STO "Ymin",
    "10" STO "Ymax",
    PI_SYM "/2" STO "Xscl",
    "DispGraph",
};

static double s_a, s_b;
static double f_target(double x) { return s_a * sin(s_b * x); }

/* A sin BX with A and B whole numbers from 1 to 10; your C sin DX, 0 at
 * first, lies on the axis. Guess right and the curves are one. */
static void test_guess(void)
{
    start();
    UiTest_Press("MODE DOWN DOWN RIGHT ENTER 2nd CLEAR");   /* Deg: the program sets Rad */
    enter_program("5", "GUESS", k_guess_keys, COUNT(k_guess_keys));
    assert_listing(4, k_guess, COUNT(k_guess));

    run("5");
    TEST_ASSERT_TRUE_MESSAGE(Graph_IsVisible(), "the graph is plotted, and stays");
    s_a = *var('A');
    s_b = *var('B');
    TEST_ASSERT_TRUE(s_a >= 1 && s_a <= 10 && s_a == floor(s_a));
    TEST_ASSERT_TRUE(s_b >= 1 && s_b <= 10 && s_b == floor(s_b));
    TEST_ASSERT_EQUAL_STRING("Asin BX", Graph_GetState()->equations[0]);
    TEST_ASSERT_EQUAL_STRING("Csin DX", Graph_GetState()->equations[1]);

    keys("2nd CLEAR CLEAR @A STO #C ENTER @B STO #D ENTER GRAPH");
    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_target);
    GraphProbe_ExpectFunction(1, f_target);
    GraphProbe_Verify("the guess on the target (p. 9-20)");
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_linear_system);
    RUN_TEST(test_newton);
    RUN_TEST(test_simpson);
    RUN_TEST(test_function_table);
    RUN_TEST(test_tangent);
    RUN_TEST(test_guess);
    return UNITY_END();
}
