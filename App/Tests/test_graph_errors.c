/**
 * @file    test_graph_errors.c
 * @brief   Errors while graphing. Errors 01-04 only leave a point undefined
 *          (p. B-4: "Errors 1 through 4 do not occur during graphing");
 *          any other stops graphing with the error screen (p. 1-26), from
 *          every key that draws the graph. Goto Error opens the Y= editor
 *          at the error; RANGE has no Goto (p. B-5).
 */
#include "unity.h"
#include <math.h>
#include <string.h>

#include "graph_probe.h"
#include "ui_test.h"
#include "graph.h"
#include "prgm_exec.h"
#include "calc_state.h"

void setUp(void) { GraphProbe_Reset(); }
void tearDown(void) {}

static double f_sq(double x) { return x * x; }
static double f_sqrt(double x) { return x < 0 ? (double)NAN : sqrt(x); }
static double f_inv(double x) { return x == 0 ? (double)NAN : 1 / x; }

static void assert_error_screen(const char *what)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_ERROR_SCREEN, UiTest_Mode(), what);
}

/* A selected function that doesn't parse: ERROR 06 SYNTAX, whatever key
 * draws the graph. */
static void test_syntax_error_stops_graphing(void)
{
    static const char *const keys[] = {"GRAPH", "TRACE", "ZOOM 6", "ZOOM 2"};
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
        GraphProbe_Reset();
        GraphProbe_SetY(0, "X^2");
        GraphProbe_SetY(1, "2+*X");
        UiTest_Press(keys[i]);
        assert_error_screen(keys[i]);
    }
}

/* Goto Error: the Y= editor, on that function, the cursor where the error
 * was found: here the unknown character, which the 5 typed over replaces.
 * Fixed, it graphs. */
static void test_goto_opens_the_function_at_the_error(void)
{
    GraphProbe_SetY(0, "X^2");
    GraphProbe_SetY(1, "2+@X");
    UiTest_Press("GRAPH");
    assert_error_screen("unknown character");
    UiTest_Press("1");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_YEQ, UiTest_Mode());
    UiTest_Press("5");
    TEST_ASSERT_EQUAL_STRING("2+5X", Graph_GetState()->equations[1]);
    TEST_ASSERT_EQUAL_STRING("X^2", Graph_GetState()->equations[0]);

    GraphProbe_SetY(1, "\xE2\x88\x9A"
                       "X");   /* √X */
    UiTest_Press("GRAPH");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_FREE_CURSOR, UiTest_Mode());
    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_sq);
    GraphProbe_ExpectFunction(1, f_sqrt);
    GraphProbe_Verify("graphs once fixed");
}

/* An operator without its operand: Goto puts the cursor on it, "at the
 * location where the error was detected" (p. 1-26), and 5 typed replaces
 * it. A function that just stops: the cursor at its end. */
static void test_goto_a_missing_operand(void)
{
    GraphProbe_SetY(2, "2+*X");
    UiTest_Press("GRAPH 1");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_YEQ, UiTest_Mode());
    UiTest_Press("5");
    TEST_ASSERT_EQUAL_STRING("2+5X", Graph_GetState()->equations[2]);

    GraphProbe_SetY(2, "2X-");
    UiTest_Press("GRAPH 1 1");
    TEST_ASSERT_EQUAL_STRING("2X-1", Graph_GetState()->equations[2]);
}

/* Errors 01-04 leave points undefined and never stop the graph (p. B-4):
 * √X is imaginary at Xmin = -10, where graphing checks each function first,
 * and 1/X divides by zero at X = 0. */
static void test_math_errors_do_not_stop(void)
{
    GraphProbe_SetY(0, "\xE2\x88\x9A"
                       "X");
    GraphProbe_SetY(1, "1/X");
    UiTest_Press("GRAPH");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_FREE_CURSOR, UiTest_Mode());
    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_sqrt);
    GraphProbe_ExpectFunction(1, f_inv);
    GraphProbe_Verify("sqrt and 1/X");
}

/* Quit (or CLEAR) goes to the Home screen. */
static void test_quit_goes_home(void)
{
    GraphProbe_SetY(0, "2+*X");
    UiTest_Press("GRAPH 2");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    TEST_ASSERT_FALSE(Graph_IsVisible());
}

/* An unselected function is not graphed, so its error doesn't stop the
 * graph (p. 3-6). */
static void test_unselected_error_is_ignored(void)
{
    GraphProbe_SetY(0, "X^2");
    GraphProbe_SetY(1, "2+*X");
    Graph_SetEquationEnabled(1, false);
    UiTest_Press("GRAPH");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_FREE_CURSOR, UiTest_Mode());
    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_sq);
    GraphProbe_Verify("Y2 unselected");
}

/* Parametric: Goto opens the parametric Y= editor on the half in error,
 * the cursor on the operator without its operand, as above. */
static void test_parametric_goto(void)
{
    Graph_SetParamMode(true);
    GraphProbe_SetParam(0, "3cos T", "2sin T");
    GraphProbe_SetParam(1, "T", "2+*T");
    UiTest_Press("GRAPH");
    assert_error_screen("Y2t");
    UiTest_Press("1");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_PARAM_YEQ, UiTest_Mode());
    UiTest_Press("5");
    TEST_ASSERT_EQUAL_STRING("2+5T", Graph_GetState()->param_y[1]);
    TEST_ASSERT_EQUAL_STRING("T", Graph_GetState()->param_x[1]);
}

/* Xmin >= Xmax from any key that graphs, not only RANGE's GRAPH: ERROR 11,
 * no Goto (1 does nothing). */
static void test_range_error_from_any_key(void)
{
    GraphProbe_SetY(0, "X");
    UiTest_Press("RANGE 2 0 ENTER Y=");   /* Xmin = 20 > Xmax = 10 */
    UiTest_Press("GRAPH");
    assert_error_screen("GRAPH from Y=");
    UiTest_Press("1");
    assert_error_screen("no Goto for RANGE");
    UiTest_Press("CLEAR TRACE");
    assert_error_screen("TRACE");
}

/* DispGraph in a program: the error stops the program (p. 8-7), as any
 * error in it does. */
static void test_dispgraph_stops_the_program(void)
{
    GraphProbe_SetY(0, "2+*X");
    Prgm_ClearSlot(0);
    Prgm_SetName(0, "G");
    Prgm_SetBody(0, "DispGraph\n1→A");
    CalcState_Get()->vars['A' - 'A'] = 0.0;
    UiTest_Press("PRGM 1 ENTER");
    assert_error_screen("DispGraph");
    UiTest_Press("2");
    TEST_ASSERT_FALSE(Prgm_IsRunning());
    TEST_ASSERT_EQUAL_DOUBLE(0.0, CalcState_Get()->vars['A' - 'A']);   /* 1→A never ran */
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_syntax_error_stops_graphing);
    RUN_TEST(test_goto_opens_the_function_at_the_error);
    RUN_TEST(test_goto_a_missing_operand);
    RUN_TEST(test_math_errors_do_not_stop);
    RUN_TEST(test_quit_goes_home);
    RUN_TEST(test_unselected_error_is_ignored);
    RUN_TEST(test_parametric_goto);
    RUN_TEST(test_range_error_from_any_key);
    RUN_TEST(test_dispgraph_stops_the_program);
    return UNITY_END();
}
