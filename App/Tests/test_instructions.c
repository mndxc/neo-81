/**
 * @file    test_instructions.c
 * @brief   The STAT and Y-VARS ON/OFF instructions, and ClrDraw: their menus
 *          copy the instruction to the cursor, and ENTER runs it, on the Home
 *          screen or as a program line, pressed on the whole calculator.
 *
 * Guidebook: STAT p. 7-2 ("the name of that instruction is copied to the
 * current cursor location"), 7-3, 7-6, 7-7, 7-8, 7-14; Y-VARS ON/OFF p. 3-19;
 * ClrDraw p. 5-4; any Home instruction in a program p. 8-4. The VARS
 * statistics variables, which these calculate, p. 7-10 and 7-11.
 */

#include "unity.h"
#include <stdio.h>
#include <string.h>
#include "ui_test.h"
#include "graph.h"
#include "graph_probe.h"
#include "ui_stat.h"
#include "prgm_exec.h"
#include "calc_state.h"
#include "expr_editor.h"
#include "ui_error.h"
#include "calc_store.h"

#define WHITE 0xFFFFu

/* Data (1,3) (2,5) (3,7): Y = 1 + 2X exactly. */
static void set_line_data(void)
{
    StatData_t d = {0};
    for (int i = 0; i < 3; i++) {
        d.list_x[i] = 3 - i;   /* stored backwards, so the sorts have work */
        d.list_y[i] = 7 - 2 * i;
    }
    d.list_len = 3;
    Stat_SetData(&d);
}

static void setup(void)
{
    GraphProbe_Reset();
    set_line_data();
    UiTest_Press("2nd CLEAR CLEAR");
}

static uint16_t at(double x, double y) { return UiTest_Pixel(Graph_MathXToPx(x), Graph_MathYToPx(y)); }

/* Run program 1 with @p body; it ends by storing 1 to A, so A says whether
 * it ran to the end without an error. */
static void run_program(const char *body)
{
    char full[256];
    snprintf(full, sizeof full, "%s\n1→A", body);
    Prgm_ClearSlot(0);
    Prgm_SetName(0, "S");
    Prgm_SetBody(0, full);
    CalcState_Get()->vars['A' - 'A'] = 0.0;
    UiTest_Press("CLEAR PRGM 1 ENTER");
    TEST_ASSERT_FALSE_MESSAGE(Prgm_IsRunning(), "the program ended");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(1.0, CalcState_Get()->vars['A' - 'A'], "it ran to the end, no error");
}

/* ---- The menus copy the instruction (p. 7-2, 3-19, 5-4) --------------------- */

static void test_menus_copy_the_instruction(void)
{
    static const struct {
        const char *keys;
        const char *typed;
    } k[] = {
        {"2nd MATRX 1", "1-Var"},
        {"2nd MATRX 2", "LinReg"},
        {"2nd MATRX 3", "LnReg"},
        {"2nd MATRX 4", "ExpReg"},
        {"2nd MATRX 5", "PwrReg"},
        {"2nd MATRX RIGHT 1", "Hist"},
        {"2nd MATRX RIGHT 2", "Scatter"},
        {"2nd MATRX RIGHT 3", "xyLine"},
        {"2nd MATRX LEFT 2", "ClrStat"},
        {"2nd MATRX LEFT 3", "xSort"},
        {"2nd MATRX LEFT 4", "ySort"},
        {"2nd VARS RIGHT 1", "All-On"},
        {"2nd VARS RIGHT 3", "Y\xE2\x82\x82-On"},
        {"2nd VARS RIGHT 6", "X\xE2\x82\x81t-On"},
        {"2nd VARS LEFT 1", "All-Off"},
        {"2nd VARS LEFT 5", "Y\xE2\x82\x84-Off"},
        {"2nd VARS LEFT 8", "X\xE2\x82\x83t-Off"},
        {"2nd PRGM 1", "ClrDraw"},
    };
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++) {
        setup();
        UiTest_Press(k[i].keys);
        TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), k[i].keys);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(k[i].typed, ExprEditor_GetBuf(), k[i].keys);
    }
}

/* ClrStat, from the menu into the program editor, is copied too: it must not
 * clear the data while the program is being written. */
static void test_editor_gets_the_instruction(void)
{
    setup();
    Prgm_ClearSlot(0);
    Prgm_SetName(0, "S");
    UiTest_Press("PRGM RIGHT 1 2nd MATRX LEFT 2");
    TEST_ASSERT_EQUAL_INT(MODE_PRGM_EDITOR, UiTest_Mode());
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(3, Stat_GetData()->list_len, "the data is still there");
    UiTest_Press("2nd CLEAR");
    TEST_ASSERT_EQUAL_STRING("ClrStat", Prgm_GetBody(0));
}

/* ---- ENTER on the Home screen ------------------------------------------------ */

/* ClrStat clears the data (X blank, Y 1) and shows Done (p. 7-3). */
static void test_clrstat(void)
{
    setup();
    UiTest_Press("2nd MATRX LEFT 2 ENTER");
    TEST_ASSERT_EQUAL_UINT8(0, Stat_GetData()->list_len);
    TEST_ASSERT_EQUAL_STRING("Done", UiTest_LastResult());
}

/* xSort and ySort order the points, each pair kept together (p. 7-6). */
static void test_sorts(void)
{
    setup();
    UiTest_Press("2nd MATRX LEFT 3 ENTER");
    TEST_ASSERT_EQUAL_DOUBLE(1, Stat_GetData()->list_x[0]);
    TEST_ASSERT_EQUAL_DOUBLE(3, Stat_GetData()->list_y[0]);
    TEST_ASSERT_EQUAL_STRING("Done", UiTest_LastResult());
    UiTest_Press("CLEAR 2nd MATRX LEFT 4 ENTER");
    TEST_ASSERT_EQUAL_DOUBLE(3, Stat_GetData()->list_y[0]);
}

/* LinReg calculates and shows the results (p. 7-8); a key goes home. */
static void test_linreg(void)
{
    setup();
    UiTest_Press("2nd MATRX 2 ENTER");
    TEST_ASSERT_EQUAL_INT(MODE_STAT_RESULTS, UiTest_Mode());
    TEST_ASSERT_TRUE(Stat_GetResults()->valid);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, Stat_GetResults()->reg_a);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 2.0, Stat_GetResults()->reg_b);
    UiTest_Press("CLEAR");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
}

/* 1-Var: the mean of X with Y as the frequency (p. 7-7). */
static void test_one_var(void)
{
    setup();
    UiTest_Press("2nd MATRX 1 ENTER");
    TEST_ASSERT_EQUAL_INT(MODE_STAT_RESULTS, UiTest_Mode());
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, (3 * 1 + 5 * 2 + 7 * 3) / 15.0, Stat_GetResults()->mean_x);
}

/* Scatter plots the points on the graph (p. 7-14). */
static void test_scatter(void)
{
    setup();
    UiTest_Press("2nd MATRX RIGHT 2 ENTER");
    TEST_ASSERT_EQUAL_HEX16(WHITE, at(2, 5));
}

/* All-Off, then Y₂-On: only Y2 is selected (p. 3-19). */
static void test_on_off(void)
{
    setup();
    for (int i = 0; i < 4; i++)
        Graph_SetEquationEnabled((uint8_t)i, true);
    Graph_SetParamEnabled(2, true);
    UiTest_Press("2nd VARS LEFT 1 ENTER");
    const GraphState_t *gs = Graph_GetState();
    for (int i = 0; i < 4; i++)
        TEST_ASSERT_FALSE(gs->enabled[i]);
    TEST_ASSERT_FALSE(gs->param_enabled[2]);
    TEST_ASSERT_EQUAL_STRING("Done", UiTest_LastResult());
    UiTest_Press("CLEAR 2nd VARS RIGHT 3 ENTER");
    TEST_ASSERT_TRUE(gs->enabled[1]);
    TEST_ASSERT_FALSE(gs->enabled[0]);
    UiTest_Press("CLEAR 2nd VARS RIGHT 8 ENTER");
    TEST_ASSERT_TRUE(gs->param_enabled[2]);
}

/* ClrDraw from the menu, then ENTER, erases the drawings (p. 5-4). */
static void test_clrdraw(void)
{
    setup();
    UiTest_Press("2nd PRGM 2 (-) 5 ALPHA . (-) 5 ALPHA . 5 ALPHA . 5 ) ENTER");
    TEST_ASSERT_EQUAL_HEX16(WHITE, at(5, 5));
    UiTest_Press("2nd CLEAR 2nd PRGM 1 ENTER");
    TEST_ASSERT_EQUAL_STRING("Done", UiTest_LastResult());
    UiTest_Press("GRAPH");
    TEST_ASSERT_EQUAL_HEX16(0, at(5, 5));
}

/* ---- In a program (p. 8-4) ------------------------------------------------- */

static void test_program_stat(void)
{
    setup();
    run_program("xSort\nLinReg");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(1, Stat_GetData()->list_x[0], "xSort ran");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, 2.0, Stat_GetResults()->reg_b, "LinReg ran");

    run_program("1-Var\nySort");
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, (3 * 1 + 5 * 2 + 7 * 3) / 15.0, Stat_GetResults()->mean_x);

    run_program("Scatter");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, at(3, 7), "Scatter ran");

    run_program("ClrStat");
    TEST_ASSERT_EQUAL_UINT8(0, Stat_GetData()->list_len);
}

static void test_program_on_off(void)
{
    setup();
    Graph_SetEquationEnabled(0, true);
    run_program("All-Off\nY\xE2\x82\x83-On\nX\xE2\x82\x82t-On");
    const GraphState_t *gs = Graph_GetState();
    TEST_ASSERT_FALSE(gs->enabled[0]);
    TEST_ASSERT_TRUE(gs->enabled[2]);
    TEST_ASSERT_TRUE(gs->param_enabled[1]);
    run_program("All-On\nY\xE2\x82\x81-Off");
    TEST_ASSERT_FALSE(gs->enabled[0]);
    TEST_ASSERT_TRUE(gs->enabled[3]);
    TEST_ASSERT_TRUE(gs->param_enabled[0]);
}

/* Hist with too many bars stops the program with ERROR 16 (p. B-6). */
static void test_program_hist_error(void)
{
    setup();
    Graph_SetWindow(-10, 10, -10, 10, 0.1, 1, 1);   /* 200 bars */
    Prgm_ClearSlot(0);
    Prgm_SetName(0, "S");
    Prgm_SetBody(0, "Hist\n1→A");
    CalcState_Get()->vars['A' - 'A'] = 0.0;
    UiTest_Press("CLEAR PRGM 1 ENTER");
    TEST_ASSERT_EQUAL_INT(MODE_ERROR_SCREEN, UiTest_Mode());
    TEST_ASSERT_EQUAL_DOUBLE(0.0, CalcState_Get()->vars['A' - 'A']);
    UiTest_Press("2");
}

/* ---- Errors and results screens (p. 7-7, 7-8, B-4 to B-6) ------------------ */

static void set_points(int n, const double *x, const double *y)
{
    StatData_t d = {0};
    for (int i = 0; i < n; i++) {
        d.list_x[i] = x[i];
        d.list_y[i] = y[i];
    }
    d.list_len = (uint8_t)n;
    Stat_SetData(&d);
}

/* Each instruction and data it can't use: the error screen with its ERROR. */
static void test_stat_errors_on_home(void)
{
    static const struct {
        const char *why;
        const char *keys;
        int         n;
        double      x[3], y[3];
        const char *error;
    } k[] = {
        {"LinReg, one point", "2nd MATRX 2", 1, {1}, {2}, "ERROR 18 INVALID"},
        {"1-Var, one point", "2nd MATRX 1", 1, {1}, {2}, "ERROR 18 INVALID"},
        {"1-Var, frequency 1.5", "2nd MATRX 1", 2, {1, 2}, {1, 1.5}, "ERROR 18 INVALID"},
        {"1-Var, frequency -1", "2nd MATRX 1", 2, {1, 2}, {-1, 2}, "ERROR 18 INVALID"},
        {"LinReg, vertical", "2nd MATRX 2", 3, {2, 2, 2}, {1, 2, 3}, "ERROR 02 MATH"},
        {"LinReg, horizontal", "2nd MATRX 2", 3, {1, 2, 3}, {4, 4, 4}, "ERROR 02 MATH"},
        {"LnReg, X = 0", "2nd MATRX 3", 3, {0, 1, 2}, {1, 2, 3}, "ERROR 04 MATH"},
        {"ExpReg, Y < 0", "2nd MATRX 4", 3, {1, 2, 3}, {1, -2, 3}, "ERROR 04 MATH"},
        {"PwrReg, X < 0", "2nd MATRX 5", 3, {-1, 2, 3}, {1, 2, 3}, "ERROR 04 MATH"},
    };
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++) {
        setup();
        set_points(k[i].n, k[i].x, k[i].y);
        UiTest_Press(k[i].keys);
        UiTest_Press("ENTER");
        TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_ERROR_SCREEN, UiTest_Mode(), k[i].why);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(k[i].error, Error_GetText(), k[i].why);
        UiTest_Press("2");
    }
}

/* An error stops the program (p. 8-7), and the results stay as they were. */
static void test_stat_error_stops_a_program(void)
{
    setup();
    UiTest_Press("2nd MATRX 2 ENTER CLEAR");   /* good results: a=1, b=2 */
    const double x[3] = {2, 2, 2}, y[3] = {1, 2, 3};
    set_points(3, x, y);
    Prgm_ClearSlot(0);
    Prgm_SetName(0, "S");
    Prgm_SetBody(0, "LinReg\n1→A");
    CalcState_Get()->vars['A' - 'A'] = 0.0;
    UiTest_Press("CLEAR PRGM 1 ENTER");
    TEST_ASSERT_EQUAL_INT(MODE_ERROR_SCREEN, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("ERROR 02 MATH", Error_GetText());
    UiTest_Press("2");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(0.0, CalcState_Get()->vars['A' - 'A'], "1→A never ran");
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 2.0, Stat_GetResults()->reg_b);
}

/* a and b are the VARS LR variables (p. 7-9): A and B, which a program may
 * be using, stay as they were. */
static void test_regression_leaves_a_and_b(void)
{
    setup();
    CalcState_Get()->vars['A' - 'A'] = 11.0;
    CalcState_Get()->vars['B' - 'A'] = 12.0;
    UiTest_Press("2nd MATRX 2 ENTER");
    TEST_ASSERT_EQUAL_DOUBLE(11.0, CalcState_Get()->vars['A' - 'A']);
    TEST_ASSERT_EQUAL_DOUBLE(12.0, CalcState_Get()->vars['B' - 'A']);
}

/* 1-Var shows x̄, Σx, Σx², Sx, σx, n (p. 7-7); a regression a, b, r (p. 7-8). */
static void test_results_screens(void)
{
    setup();
    const double x[2] = {2, 5}, f[2] = {3, 2};   /* 2 2 2 5 5 */
    set_points(2, x, f);
    UiTest_Press("2nd MATRX 1 ENTER");
    TEST_ASSERT_EQUAL_STRING("x\xCC\x84=3.2\n\xCE\xA3x=16\n\xCE\xA3x\xC2\xB2=62\n"
                             "Sx=1.643167673\n\xCF\x83x=1.469693846\nn=5",
                             Stat_GetResultsText());
    UiTest_Press("CLEAR");
    set_line_data();
    UiTest_Press("2nd MATRX 2 ENTER");
    TEST_ASSERT_EQUAL_STRING("a=1\nb=2\nr=1", Stat_GetResultsText());
}

void setUp(void) {}
void tearDown(void) {}

/* VARS copies a statistics variable's name, and a line reads it when it
 * runs (p. 7-11): a program sees the latest results, and one not yet
 * calculated is ERROR 08. After 1-Var, a has no value. */
static void test_vars_statistics(void)
{
    setup();
    UiTest_Press("2nd MATRX LEFT 2 ENTER CLEAR");   /* ClrStat: no results */
    set_line_data();
    UiTest_Press("VARS 2");
    TEST_ASSERT_EQUAL_STRING(Calc_StatVarName(CALC_STAT_MEAN_X), ExprEditor_GetBuf());
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_INT(MODE_ERROR_SCREEN, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("ERROR 08 MEMORY", Error_GetText());
    UiTest_Press("2");

    char body[64];
    snprintf(body, sizeof body, "LinReg\n%s" CALC_STORE_ARROW "B",
             Calc_StatVarName(CALC_STAT_MEAN_X));
    run_program(body);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 2.0, CalcState_Get()->vars['B' - 'A']);
    const double x[3] = {4, 5, 6}, y[3] = {1, 2, 4};
    set_points(3, x, y);
    run_program(body);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 5.0, CalcState_Get()->vars['B' - 'A']);

    UiTest_Press("CLEAR 2nd MATRX 1 ENTER CLEAR VARS RIGHT RIGHT 1 ENTER");
    TEST_ASSERT_EQUAL_STRING("ERROR 08 MEMORY", Error_GetText());
    UiTest_Press("2");
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_menus_copy_the_instruction);
    RUN_TEST(test_editor_gets_the_instruction);
    RUN_TEST(test_clrstat);
    RUN_TEST(test_sorts);
    RUN_TEST(test_linreg);
    RUN_TEST(test_one_var);
    RUN_TEST(test_scatter);
    RUN_TEST(test_on_off);
    RUN_TEST(test_clrdraw);
    RUN_TEST(test_program_stat);
    RUN_TEST(test_program_on_off);
    RUN_TEST(test_program_hist_error);
    RUN_TEST(test_stat_errors_on_home);
    RUN_TEST(test_stat_error_stops_a_program);
    RUN_TEST(test_regression_leaves_a_and_b);
    RUN_TEST(test_results_screens);
    RUN_TEST(test_vars_statistics);
    return UNITY_END();
}
