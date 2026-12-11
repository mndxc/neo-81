/**
 * @file    test_vars_screens.c
 * @brief   The VARS and Y-VARS menus, pressed key by key on the whole
 *          calculator: the RANGE variables (p. 3-17), the functions as
 *          variables and as store destinations (p. 3-18), the matrix
 *          dimensions (p. 6-11) and the statistical results (p. 7-10 to
 *          7-13). Y-VARS ON/OFF are in test_instructions.c.
 */

#include "unity.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "ui_test.h"
#include "graph.h"
#include "ui_stat.h"
#include "prgm_exec.h"
#include "calc_state.h"
#include "expr_editor.h"
#include "ui_error.h"
#include "calc_store.h"

#define STO CALC_STORE_ARROW
#define Y1  "Y\xE2\x82\x81"
#define Y2  "Y\xE2\x82\x82"
#define Y3  "Y\xE2\x82\x83"
#define X1T "X\xE2\x82\x81t"

static const GraphState_t *gs(void) { return Graph_GetState(); }
static CalcMatrix_t       *mat(int i) { return &CalcState_Get()->matrices[i]; }
static double             *var(char c) { return &CalcState_Get()->vars[c - 'A']; }

static void start(void) { UiTest_Start(); }

/* Enter @p keys on a blank Home line; the result must not be an error. */
static void home(const char *keys)
{
    UiTest_Press("CLEAR");
    UiTest_Press(keys);
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), keys);
}

/* Enter @p keys on a blank Home line: the error screen, showing @p error. */
static void home_error(const char *keys, const char *error)
{
    UiTest_Press("CLEAR");
    UiTest_Press(keys);
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_ERROR_SCREEN, UiTest_Mode(), keys);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(error, Error_GetText(), keys);
    UiTest_Press("2");   /* Quit */
}

/* Run a STAT CALC instruction (@p keys) from the Home screen; its results
 * screen comes up and CLEAR leaves it. */
static void stat(const char *keys)
{
    UiTest_Press("CLEAR");
    UiTest_Press(keys);
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_STAT_RESULTS, UiTest_Mode(), keys);
    UiTest_Press("CLEAR");
}

/* @p keys on a blank Home line copy @p typed. */
static void copies(const char *keys, const char *typed)
{
    UiTest_Press("CLEAR");
    UiTest_Press(keys);
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), keys);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(typed, ExprEditor_GetBuf(), keys);
}

/* Run program 1 with @p body; it ends by storing 1 to Z, so Z says whether
 * it ran to the end without an error. */
static void run_program(const char *body)
{
    char full[256];
    snprintf(full, sizeof full, "%s\n1" STO "Z", body);
    Prgm_ClearSlot(0);
    Prgm_SetName(0, "V");
    Prgm_SetBody(0, full);
    *var('Z') = 0.0;
    UiTest_Press("CLEAR PRGM 1 ENTER");
    TEST_ASSERT_FALSE_MESSAGE(Prgm_IsRunning(), "the program ended");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(1.0, *var('Z'), "it ran to the end, no error");
}

/* Data (1,3) (2,5) (3,7): Y = 1 + 2X exactly. */
static void set_line_data(void)
{
    StatData_t d = {0};
    for (int i = 0; i < 3; i++) {
        d.list_x[i] = i + 1;
        d.list_y[i] = 3 + 2 * i;
    }
    d.list_len = 3;
    Stat_SetData(&d);
}

/* ---- The RANGE variables (p. 3-17) ------------------------------------------ */

/* VARS LEFT is the RNG menu; selecting a variable copies its name. Tstep,
 * the tenth, is below the arrow and is key 0. */
static void test_rng_copies_the_name(void)
{
    static const char *const names[10] = {"Xmin", "Xmax", "Xscl", "Ymin", "Ymax",
                                          "Yscl", "Xres", "Tmin", "Tmax", "Tstep"};
    start();
    for (int i = 0; i < 10; i++) {
        char keys[32];
        snprintf(keys, sizeof keys, "VARS LEFT %d", (i + 1) % 10);
        copies(keys, names[i]);
    }
}

/* value STO▸ VARS RNG name ENTER stores to the RANGE variable (p. 3-17);
 * the value can be an expression. */
static void test_store_to_a_range_variable(void)
{
    start();
    home("2 * 3 STO VARS LEFT 1");
    TEST_ASSERT_EQUAL_DOUBLE(6.0, gs()->x_min);
    TEST_ASSERT_EQUAL_STRING("6", UiTest_LastResult());
    home("2 0 STO VARS LEFT 2");
    home("(-) 5 STO VARS LEFT 4");
    home("5 STO VARS LEFT 5");
    home("2 STO VARS LEFT 3");
    home("0 STO VARS LEFT 6");
    home("3 STO VARS LEFT 7");
    home("1 STO VARS LEFT 8");
    home("4 STO VARS LEFT 9");
    home(". 5 STO VARS LEFT 0");
    TEST_ASSERT_EQUAL_DOUBLE(20.0, gs()->x_max);
    TEST_ASSERT_EQUAL_DOUBLE(2.0, gs()->x_scl);
    TEST_ASSERT_EQUAL_DOUBLE(-5.0, gs()->y_min);
    TEST_ASSERT_EQUAL_DOUBLE(5.0, gs()->y_max);
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(0.0, gs()->y_scl, "0 turns the tick marks off (p. 3-7)");
    TEST_ASSERT_EQUAL_DOUBLE(3.0, gs()->x_res);
    TEST_ASSERT_EQUAL_DOUBLE(1.0, gs()->t_min);
    TEST_ASSERT_EQUAL_DOUBLE(4.0, gs()->t_max);
    TEST_ASSERT_EQUAL_DOUBLE(0.5, gs()->t_step);
}

/* "You also can recall a RANGE variable into an expression" (p. 3-17). */
static void test_recall_a_range_variable(void)
{
    start();
    home("VARS LEFT 2");
    TEST_ASSERT_EQUAL_STRING("10", UiTest_LastResult());
    home("VARS LEFT 2 - VARS LEFT 1");
    TEST_ASSERT_EQUAL_STRING("20", UiTest_LastResult());
}

/* Xres is an integer from 1 to 8: anything else is ERROR 16 (p. 3-7, B-6),
 * and the value is not stored. */
static void test_xres_is_1_to_8(void)
{
    start();
    home_error("9 STO VARS LEFT 7", "ERROR 16 INVALID");
    home_error("0 STO VARS LEFT 7", "ERROR 16 INVALID");
    home_error("2 . 5 STO VARS LEFT 7", "ERROR 16 INVALID");
    TEST_ASSERT_EQUAL_DOUBLE(1.0, gs()->x_res);
    home("8 STO VARS LEFT 7");
    TEST_ASSERT_EQUAL_DOUBLE(8.0, gs()->x_res);
}

/* In a program, a RANGE variable is read when the line runs, and stored
 * to (p. 3-17 "or in a program"). */
static void test_range_variables_in_a_program(void)
{
    start();
    run_program("Xmax" STO "B\n3" STO "Xmax\nXmax" STO "C");
    TEST_ASSERT_EQUAL_DOUBLE(10.0, *var('B'));
    TEST_ASSERT_EQUAL_DOUBLE(3.0, *var('C'));
    TEST_ASSERT_EQUAL_DOUBLE(3.0, gs()->x_max);
}

/* ---- The matrix dimensions (p. 6-11) ---------------------------------------- */

/* VARS RIGHT RIGHT RIGHT is the DIM menu; each item copies its name. */
static void test_dim_copies_the_name(void)
{
    static const char *const names[7] = {"Arow", "Acol", "Brow", "Bcol", "Crow", "Ccol", "Dim{x}"};
    start();
    for (int i = 0; i < 7; i++) {
        char keys[40];
        snprintf(keys, sizeof keys, "VARS RIGHT RIGHT RIGHT %d", i + 1);
        copies(keys, names[i]);
    }
}

/* "values can be stored directly to matrix dimension variables" (p. 6-11),
 * 1 to 6 (B-6: otherwise ERROR 16). */
static void test_store_a_dimension(void)
{
    start();
    home("2 STO VARS RIGHT RIGHT RIGHT 1");
    home("1 + 3 STO VARS RIGHT RIGHT RIGHT 4");
    TEST_ASSERT_EQUAL_INT(2, mat(0)->rows);
    TEST_ASSERT_EQUAL_INT(4, mat(1)->cols);
    home_error("7 STO VARS RIGHT RIGHT RIGHT 5", "ERROR 16 INVALID");
    home_error("0 STO VARS RIGHT RIGHT RIGHT 5", "ERROR 16 INVALID");
    home_error("1 . 5 STO VARS RIGHT RIGHT RIGHT 6", "ERROR 16 INVALID");
    TEST_ASSERT_EQUAL_INT_MESSAGE(6, mat(2)->rows, "as RESET left it (p. 1-28)");
    TEST_ASSERT_EQUAL_INT(6, mat(2)->cols);
}

/* "When the expression is evaluated, the value in the matrix dimension is
 * used" (p. 6-11): read when the line runs, so a program sees the latest. */
static void test_dimension_in_an_expression(void)
{
    start();
    home("2 STO VARS RIGHT RIGHT RIGHT 1");
    home("3 STO VARS RIGHT RIGHT RIGHT 2");
    home("VARS RIGHT RIGHT RIGHT 1 * VARS RIGHT RIGHT RIGHT 2");
    TEST_ASSERT_EQUAL_STRING("6", UiTest_LastResult());
    run_program("Arow" STO "B\n5" STO "Arow\nArow" STO "C");
    TEST_ASSERT_EQUAL_DOUBLE(2.0, *var('B'));
    TEST_ASSERT_EQUAL_DOUBLE(5.0, *var('C'));
}

/* Dim{x} is the data list's physical length: for one-variable data with
 * frequencies it differs from n (p. 7-11). */
static void test_dim_x(void)
{
    start();
    StatData_t d = {0};
    d.list_x[0] = 4, d.list_y[0] = 3;
    d.list_x[1] = 6, d.list_y[1] = 2;
    d.list_len = 2;
    Stat_SetData(&d);
    stat("2nd MATRX 1");   /* 1-Var */
    home("VARS RIGHT RIGHT RIGHT 7");
    TEST_ASSERT_EQUAL_STRING("2", UiTest_LastResult());
    home("VARS 1");
    TEST_ASSERT_EQUAL_STRING("5", UiTest_LastResult());
}

/* Storing to Dim{x} sets the list's length: 0 clears the data, a longer
 * list gets points X 0, Y 1 as ClrStat leaves them (p. 7-3). Past 150
 * points is ERROR 16, as for {x}(151). */
static void test_store_to_dim_x(void)
{
    start();
    set_line_data();
    home("2 STO VARS RIGHT RIGHT RIGHT 7");
    TEST_ASSERT_EQUAL_INT(2, Stat_GetData()->list_len);
    TEST_ASSERT_EQUAL_DOUBLE(5.0, Stat_GetData()->list_y[1]);
    home("4 STO VARS RIGHT RIGHT RIGHT 7");
    TEST_ASSERT_EQUAL_INT(4, Stat_GetData()->list_len);
    TEST_ASSERT_EQUAL_DOUBLE(0.0, Stat_GetData()->list_x[3]);
    TEST_ASSERT_EQUAL_DOUBLE(1.0, Stat_GetData()->list_y[3]);
    home("0 STO VARS RIGHT RIGHT RIGHT 7");
    TEST_ASSERT_EQUAL_INT(0, Stat_GetData()->list_len);
    home_error("(-) 1 STO VARS RIGHT RIGHT RIGHT 7", "ERROR 16 INVALID");
    home_error("1 5 1 STO VARS RIGHT RIGHT RIGHT 7", "ERROR 16 INVALID");
}

/* ---- The statistical results (p. 7-10 to 7-13) ----------------------------- */

/* After 1-Var only x̄, Σx, Σx², Sx, σx and n have values, with Y the
 * frequencies; ȳ is ERROR 08 (p. 7-11). After a regression all do. */
static void test_results_after_one_and_two_var(void)
{
    start();
    set_line_data();   /* 1-Var: X 1, 2, 3 with frequencies 3, 5, 7 */
    stat("2nd MATRX 1");
    home("VARS 1");
    TEST_ASSERT_EQUAL_STRING("15", UiTest_LastResult());
    home("VARS RIGHT 1");
    TEST_ASSERT_EQUAL_STRING("34", UiTest_LastResult());
    home_error("VARS 5", "ERROR 08 MEMORY");
    stat("2nd MATRX 2");   /* LinReg */
    home("VARS 5");
    TEST_ASSERT_EQUAL_STRING("5", UiTest_LastResult());
    home("VARS RIGHT 5");
    TEST_ASSERT_EQUAL_STRING("34", UiTest_LastResult());
    home("VARS RIGHT RIGHT 3");
    TEST_ASSERT_EQUAL_STRING("1", UiTest_LastResult());
}

/* "you cannot store to these variables" (p. 7-10). */
static void test_results_cannot_be_stored_to(void)
{
    start();
    home_error("5 STO VARS 1", "ERROR 06 SYNTAX");
}

/* RegEQ copies the equation with the numbers for a and b, not their names;
 * evaluating it uses the current X (p. 7-13, 9-6). */
static void test_regeq(void)
{
    start();
    set_line_data();
    stat("2nd MATRX 2");
    copies("VARS RIGHT RIGHT 4", "1+2X");
    home("4 STO X|T");
    home("VARS RIGHT RIGHT 4");
    TEST_ASSERT_EQUAL_STRING("9", UiTest_LastResult());
}

/* RegEQ can be copied to a function in the Y= list (p. 7-13, 9-6). */
static void test_regeq_to_y_list(void)
{
    start();
    set_line_data();
    stat("2nd MATRX 2");
    UiTest_Press("Y= VARS RIGHT RIGHT 4 2nd CLEAR");   /* stored as it is entered (p. 3-4) */
    TEST_ASSERT_EQUAL_STRING("1+2X", gs()->equations[0]);
}

/* RegEQ for the other models: a+b*ln(X), a*b^X, a*X^b (p. 7-9). Data on
 * Y = 1 + 2 ln X and Y = 2 * 3^X fit exactly. */
static void test_regeq_other_models(void)
{
    StatData_t d = {0};
    for (int i = 0; i < 3; i++) {
        d.list_x[i] = exp(i);
        d.list_y[i] = 1 + 2 * i;
    }
    d.list_len = 3;
    start();
    Stat_SetData(&d);
    stat("2nd MATRX 3");   /* LnReg */
    copies("VARS RIGHT RIGHT 4", "1+2*ln(X)");

    for (int i = 0; i < 3; i++) {
        d.list_x[i] = i;
        d.list_y[i] = 2 * pow(3, i);
    }
    Stat_SetData(&d);
    stat("2nd MATRX 4");   /* ExpReg */
    copies("VARS RIGHT RIGHT 4", "2*3^X");
}

/* VARS again leaves the menu, as MATH does; from Y= CLEAR goes back to Y=
 * (p. 1-18). */
static void test_vars_leaving(void)
{
    start();
    UiTest_Press("CLEAR 2 VARS VARS");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), "VARS again leaves");
    TEST_ASSERT_EQUAL_STRING("2", ExprEditor_GetBuf());
    UiTest_Press("Y= VARS CLEAR");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_YEQ, UiTest_Mode());
    UiTest_Press("2nd CLEAR");
}

/* CLEAR leaves the menu and the line as it was. */
static void test_clear_leaves_the_menu(void)
{
    start();
    UiTest_Press("CLEAR 2 + VARS LEFT CLEAR");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("2+", ExprEditor_GetBuf());
}

/* ---- Y-VARS: the functions as variables (p. 3-18) -------------------------- */

/* Each item of the Y menu copies its name. */
static void test_y_menu_copies_the_name(void)
{
    start();
    copies("2nd VARS 1", Y1);
    copies("2nd VARS 3", Y3);
    copies("2nd VARS 5", X1T);
    copies("2nd VARS 0", "Y\xE2\x82\x83t");
}

/* Leaving Y-VARS without a selection (p. 1-18): CLEAR returns to the
 * screen where you were, Y-VARS again leaves as MATH does, 2nd QUIT goes
 * Home. */
static void test_y_vars_leaving(void)
{
    start();
    UiTest_Press("CLEAR 2 2nd VARS CLEAR");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("2", ExprEditor_GetBuf());
    UiTest_Press("2nd VARS 2nd VARS");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), "Y-VARS again leaves");
    TEST_ASSERT_EQUAL_STRING("2", ExprEditor_GetBuf());
    UiTest_Press("Y= 2nd VARS CLEAR");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_GRAPH_YEQ, UiTest_Mode(), "CLEAR returns to Y=");
    UiTest_Press("2nd VARS 2nd CLEAR");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), "QUIT goes Home");
}

/* "the value of the function at the current value of X is used" (p. 3-18). */
static void test_function_as_a_variable(void)
{
    start();
    UiTest_Press("Y= X|T x^2 2nd CLEAR");
    TEST_ASSERT_EQUAL_STRING("X\xC2\xB2", gs()->equations[0]);
    home("3 STO X|T");
    home("2nd VARS 1 + 1");
    TEST_ASSERT_EQUAL_STRING("10", UiTest_LastResult());
}

/* "expression"→Yn ENTER stores the expression to the Y= list, selects the
 * function and displays Done (p. 3-18). */
static void test_defining_a_function(void)
{
    start();
    UiTest_Press("2nd VARS LEFT 3 ENTER");   /* Y₂-Off */
    UiTest_Press("CLEAR ALPHA + X|T + 2 ALPHA + STO 2nd VARS 2");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("\"X+2\"" STO Y2, ExprEditor_GetBuf(),
                                     "the name is copied to the cursor (step 3)");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("", gs()->equations[1], "nothing is stored before ENTER");
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("X+2", gs()->equations[1]);
    TEST_ASSERT_TRUE_MESSAGE(gs()->enabled[1], "the function is selected");
    TEST_ASSERT_EQUAL_STRING("Done", UiTest_LastResult());
}

/* A Y= function holds 63 characters: a longer "expression"→Yn is ERROR 07
 * MEMORY, and Yn is left as it was. */
static void test_defining_too_long_a_function(void)
{
    char keys[512] = "CLEAR ALPHA +";
    for (int i = 0; i < 31; i++)
        strcat(keys, " X|T +");
    strcat(keys, " X|T ALPHA + STO 2nd VARS 1 ENTER");   /* 63 characters */
    start();
    UiTest_Press(keys);
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    TEST_ASSERT_EQUAL_size_t(63, strlen(gs()->equations[0]));

    UiTest_Press("2nd VARS LEFT 1 ENTER");   /* Y₁-Off */
    char longer[512] = "CLEAR ALPHA +";
    for (int i = 0; i < 32; i++)
        strcat(longer, " X|T +");
    strcat(longer, " ALPHA + STO 2nd VARS 1");   /* 64 characters */
    home_error(longer, "ERROR 07 MEMORY");
    TEST_ASSERT_EQUAL_size_t(63, strlen(gs()->equations[0]));
    TEST_ASSERT_FALSE_MESSAGE(gs()->enabled[0], "not selected");
}

/* Defining a function is an instruction a program can run (p. 3-18 "on the
 * Home screen or in a program"). */
static void test_defining_a_function_in_a_program(void)
{
    start();
    run_program("\"2X\"" STO Y3 "\n4" STO "X\n" Y3 STO "B");
    TEST_ASSERT_EQUAL_STRING("2X", gs()->equations[2]);
    TEST_ASSERT_TRUE(gs()->enabled[2]);
    TEST_ASSERT_EQUAL_DOUBLE(8.0, *var('B'));
}

void setUp(void) {}
void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_rng_copies_the_name);
    RUN_TEST(test_store_to_a_range_variable);
    RUN_TEST(test_recall_a_range_variable);
    RUN_TEST(test_xres_is_1_to_8);
    RUN_TEST(test_range_variables_in_a_program);
    RUN_TEST(test_dim_copies_the_name);
    RUN_TEST(test_store_a_dimension);
    RUN_TEST(test_dimension_in_an_expression);
    RUN_TEST(test_dim_x);
    RUN_TEST(test_store_to_dim_x);
    RUN_TEST(test_results_after_one_and_two_var);
    RUN_TEST(test_results_cannot_be_stored_to);
    RUN_TEST(test_regeq);
    RUN_TEST(test_regeq_to_y_list);
    RUN_TEST(test_regeq_other_models);
    RUN_TEST(test_clear_leaves_the_menu);
    RUN_TEST(test_vars_leaving);
    RUN_TEST(test_y_menu_copies_the_name);
    RUN_TEST(test_y_vars_leaving);
    RUN_TEST(test_function_as_a_variable);
    RUN_TEST(test_defining_a_function);
    RUN_TEST(test_defining_too_long_a_function);
    RUN_TEST(test_defining_a_function_in_a_program);
    return UNITY_END();
}
