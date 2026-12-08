/**
 * @file    test_matrix_screens.c
 * @brief   Guidebook chapter 6, pressed key by key on the whole calculator:
 *          the MATRX edit screen (p. 6-3, 6-4), clearing, copying and Ans
 *          (p. 6-4, 6-5), the math functions and their errors (p. 6-6, 6-7),
 *          the row operations (p. 6-8, 6-9), elements (p. 6-10) and the
 *          worked example (p. 6-12).
 *
 * The matrix arithmetic itself is in test_calc_engine.c; storing in
 * test_calc_store.c.
 */

#include "unity.h"
#include <stdio.h>
#include <string.h>
#include "ui_test.h"
#include "calc_state.h"
#include "calc_history.h"
#include "ui_error.h"
#include "expr_editor.h"

static CalcMatrix_t *mat(int i) { return &CalcState_Get()->matrices[i]; }

/* The matrix in Ans (p. 6-5). */
static const CalcMatrix_t *ans(void)
{
    TEST_ASSERT_TRUE_MESSAGE(CalcState_Get()->ans_is_matrix, "Ans is a matrix");
    return mat((int)CalcState_Get()->ans);
}

/* Set matrix @p i to @p rows x @p cols from @p v, row by row. */
static void set_matrix(int i, int rows, int cols, const double *v)
{
    CalcMatrix_t *m = mat(i);
    memset(m, 0, sizeof *m);
    m->rows = (uint8_t)rows;
    m->cols = (uint8_t)cols;
    for (int r = 0; r < rows; r++)
        for (int c = 0; c < cols; c++)
            m->data[r][c] = v[r * cols + c];
}

/* @p m is @p rows x @p cols and holds @p v, row by row. */
static void check_matrix(const CalcMatrix_t *m, int rows, int cols, const double *v, const char *why)
{
    char msg[96];
    snprintf(msg, sizeof msg, "%s: dimensions", why);
    TEST_ASSERT_EQUAL_INT_MESSAGE(rows, m->rows, msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(cols, m->cols, msg);
    for (int r = 0; r < rows; r++)
        for (int c = 0; c < cols; c++) {
            snprintf(msg, sizeof msg, "%s: (%d,%d)", why, r + 1, c + 1);
            TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, v[r * cols + c], m->data[r][c], msg);
        }
}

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

/* ---- Defining a matrix (p. 6-3) --------------------------------------------- */

/* The edit screen opens on the row dimension; ENTER after each dimension
 * moves to the columns, then to element (1,1) (p. 6-3). */
static void test_set_the_dimensions(void)
{
    start();
    UiTest_Press("MATRX RIGHT 1");
    TEST_ASSERT_EQUAL_INT(MODE_MATRIX_EDIT, UiTest_Mode());
    UiTest_Press("2 ENTER 4 ENTER 7 ENTER");
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, mat(0)->rows, "rows");
    TEST_ASSERT_EQUAL_INT_MESSAGE(4, mat(0)->cols, "columns");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(7, mat(0)->data[0][0], "then element (1,1)");
}

/* ENTER ENTER accepts both dimensions as they are: after a reset, 6x6
 * (p. 6-2, 6-3). */
static void test_accept_the_dimensions(void)
{
    start();
    UiTest_Press("MATRX RIGHT 2 ENTER ENTER 5 ENTER 6 ENTER");
    TEST_ASSERT_EQUAL_INT(6, mat(1)->rows);
    TEST_ASSERT_EQUAL_INT(6, mat(1)->cols);
    TEST_ASSERT_EQUAL_DOUBLE(5, mat(1)->data[0][0]);
    TEST_ASSERT_EQUAL_DOUBLE(6, mat(1)->data[0][1]);
}

/* A dimension is at most six (p. 6-1, 6-3). */
static void test_dimension_up_to_six(void)
{
    start();
    UiTest_Press("MATRX RIGHT 1 2 7 ENTER 0 ENTER");
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, mat(0)->rows, "7 is not a dimension");
    TEST_ASSERT_EQUAL_INT_MESSAGE(6, mat(0)->cols, "nor is 0");
}

/* ---- Entering and editing elements (p. 6-4) --------------------------------- */

/* Values are entered row by row, ENTER moving to the next element. */
static void test_entering_elements(void)
{
    static const double v[6] = {1, 2, 3, 4, 5, 6};
    start();
    UiTest_Press("MATRX RIGHT 3 2 ENTER 3 ENTER 1 ENTER 2 ENTER 3 ENTER 4 ENTER 5 ENTER 6 ENTER");
    check_matrix(mat(2), 2, 3, v, "[C]");
}

/* Typing on a value replaces it: "the original value is cleared
 * automatically when you begin typing" (p. 6-4). */
static void test_typing_replaces_a_value(void)
{
    static const double v[4] = {123, 45, 6, 7};
    start();
    set_matrix(0, 2, 2, v);
    UiTest_Press("MATRX RIGHT 1 ENTER ENTER 9 ENTER");
    TEST_ASSERT_EQUAL_DOUBLE(9, mat(0)->data[0][0]);
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(45, mat(0)->data[0][1], "the next element is untouched");
}

/* RIGHT and LEFT put the cursor over a digit, which is typed over or
 * deleted with DEL (p. 6-4); DOWN moves to an element without changing it. */
static void test_cursor_over_digits(void)
{
    static const double v[4] = {123, 45, 6, 7};
    start();
    set_matrix(0, 2, 2, v);
    UiTest_Press("MATRX RIGHT 1 ENTER ENTER RIGHT 9 ENTER");
    TEST_ASSERT_EQUAL_DOUBLE(193, mat(0)->data[0][0]);
    UiTest_Press("RIGHT DEL ENTER");
    TEST_ASSERT_EQUAL_DOUBLE(4, mat(0)->data[0][1]);
    UiTest_Press("DOWN 8 ENTER");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(6, mat(0)->data[1][0], "DOWN leaves (2,1)");
    TEST_ASSERT_EQUAL_DOUBLE(8, mat(0)->data[1][1]);
}

/* Moving over a value leaves it as it was, not rounded to the screen. */
static void test_enter_keeps_a_value_whole(void)
{
    const double v[1] = {1.0 / 3.0};
    start();
    set_matrix(0, 1, 1, v);
    UiTest_Press("MATRX RIGHT 1 ENTER ENTER ENTER");
    TEST_ASSERT_EQUAL_DOUBLE(1.0 / 3.0, mat(0)->data[0][0]);
}

/* Leave with another screen's key, such as MATRX, or [2nd][QUIT] (p. 6-4).
 * MATRX shows the MATRX menu as it always does, so MATRX RIGHT and a
 * number edit another matrix (p. 9-2). */
static void test_leaving_the_edit_screen(void)
{
    start();
    UiTest_Press("MATRX RIGHT 1 ENTER ENTER MATRX");
    TEST_ASSERT_EQUAL_INT(MODE_MATRIX_MENU, UiTest_Mode());
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(UiTest_ScreenText(), "1:RowSwap("), "the MATRX menu first");
    UiTest_Press("RIGHT 3");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_MATRIX_EDIT, UiTest_Mode(), "MATRX RIGHT 3 edits [C]");
    UiTest_Press("2 ENTER");
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, mat(2)->rows, "[C] is the one edited");
    UiTest_Press("2nd CLEAR");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    UiTest_Press("MATRX RIGHT 1 ENTER ENTER Y=");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_YEQ, UiTest_Mode());
}

/* ---- Clearing, copying, Ans (p. 6-4, 6-5) ------------------------------------ */

/* 0→[A] sets every element to 0 (p. 6-4); [A]→[B] copies [A], dimensions
 * and all (p. 6-5). */
static void test_clear_and_copy(void)
{
    static const double v[6] = {1, 2, 3, 4, 5, 6}, zero[6] = {0};
    start();
    set_matrix(0, 2, 3, v);
    home("2nd 1 STO 2nd 2");
    check_matrix(mat(1), 2, 3, v, "[A]->[B]");
    home("0 STO 2nd 1");
    check_matrix(mat(0), 2, 3, zero, "0->[A]");
    check_matrix(mat(1), 2, 3, v, "[B] is a copy, not [A] itself");
}

/* A matrix result is Ans, and Ans→[C] keeps it (p. 6-5). Ans is the
 * result as it was: changing [A] afterwards doesn't change it. */
static void test_ans_holds_a_matrix(void)
{
    static const double v[4] = {1, 2, 3, 4}, twice[4] = {2, 4, 6, 8};
    start();
    set_matrix(0, 2, 2, v);
    home("2 2nd 1");
    check_matrix(ans(), 2, 2, twice, "2[A]");
    home("2nd (-) STO 2nd 3");
    check_matrix(mat(2), 2, 2, twice, "Ans->[C]");

    static const double changed[4] = {9, 9, 9, 9};
    home("2nd 1");
    set_matrix(0, 2, 2, changed);
    check_matrix(ans(), 2, 2, v, "Ans after [A] ENTER, [A] changed since");
}

/* The matrix shown on the Home screen scrolls with RIGHT and LEFT when it
 * doesn't fit (p. 6-5). */
static void test_wide_matrix_scrolls(void)
{
    double v[36];
    for (int i = 0; i < 36; i++)
        v[i] = 1234567 + i;
    start();
    set_matrix(0, 6, 6, v);
    home("2nd 1");
    TEST_ASSERT_EQUAL_UINT8(0, CalcHistory_GetMatrixScrollOffset());
    UiTest_Press("RIGHT RIGHT");
    TEST_ASSERT_EQUAL_UINT8(2, CalcHistory_GetMatrixScrollOffset());
    UiTest_Press("LEFT");
    TEST_ASSERT_EQUAL_UINT8(1, CalcHistory_GetMatrixScrollOffset());
}

/* ---- Matrix math (p. 6-6, 6-7) ---------------------------------------------- */

static void test_math_functions(void)
{
    static const double a[4] = {1, 2, 3, 4}, b[4] = {5, 6, 7, 8}, c[4] = {2, 0, 0, 4};
    static const struct {
        const char *keys, *what;
        double      expect[4];
    } k[] = {
        {"2nd 1 + 2nd 2", "[A]+[B]", {6, 8, 10, 12}},
        {"2nd 2 - 2nd 3", "[B]-[C]", {3, 6, 7, 4}},
        {"2nd 1 2nd 3", "[A][C]", {2, 8, 6, 16}},
        {"3 2nd 1", "3[A]", {3, 6, 9, 12}},
        {"2nd 3 x^-1", "[C]^-1", {0.5, 0, 0, 0.25}},
        {"2nd 2 x^2", "[B]^2", {67, 78, 91, 106}},
        {"2nd 2 MATRX 6", "[B]T", {5, 7, 6, 8}},
        {"MATH RIGHT 1 2nd 3 x^-1 ALPHA . 1 )", "Round([C]^-1,1)", {0.5, 0, 0, 0.3}},
        {"(-) 2nd 3", "-[C]", {-2, 0, 0, -4}},
    };
    start();
    set_matrix(0, 2, 2, a);
    set_matrix(1, 2, 2, b);
    set_matrix(2, 2, 2, c);
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++) {
        home(k[i].keys);
        check_matrix(ans(), 2, 2, k[i].expect, k[i].what);
    }
    home("MATRX 5 2nd 1");
    TEST_ASSERT_EQUAL_STRING(CALC_SYM_NEG "2", UiTest_LastResult());
}

/* Dimensions that don't suit the operation are ERROR 05 MATH, which
 * "see page 6-7" names (p. B-2). */
static void test_math_errors(void)
{
    static const double a[6] = {1, 2, 3, 4, 5, 6}, s[4] = {1, 2, 2, 4};
    start();
    set_matrix(0, 2, 3, a);
    set_matrix(1, 2, 2, s);
    home_error("2nd 1 + 2nd 2", "ERROR 05 MATH");
    home_error("2nd 1 2nd 1", "ERROR 05 MATH");
    home_error("2nd 1 x^-1", "ERROR 05 MATH");
    home_error("2nd 2 x^-1", "ERROR 05 MATH");   /* det = 0 */
    home_error("2nd 1 x^2", "ERROR 05 MATH");
    home_error("MATRX 5 2nd 1", "ERROR 05 MATH");
}

/* One temporary matrix: [A]^-1*[B]^-1 needs two, ERROR 07 MEMORY; worked
 * as the guidebook says, [A]^-1 then Ans*[B]^-1, it gives the product
 * (p. 6-6, B-2). */
static void test_one_temporary_matrix(void)
{
    static const double a[4] = {2, 0, 0, 4}, b[4] = {1, 1, 0, 1};
    static const double inv_ab[4] = {0.5, -0.5, 0, 0.25};   /* A^-1 B^-1 */
    start();
    set_matrix(0, 2, 2, a);
    set_matrix(1, 2, 2, b);
    home_error("2nd 1 x^-1 * 2nd 2 x^-1", "ERROR 07 MEMORY");
    home("2nd 1 x^-1");
    home("2nd (-) * 2nd 2 x^-1");
    check_matrix(ans(), 2, 2, inv_ab, "Ans*[B]^-1");
}

/* A temporary matrix used again in the same expression. */
static void test_temporary_used_again(void)
{
    static const double a[6]  = {1, 2, 3, 4, 5, 6};
    static const double t[6]  = {1, 4, 2, 5, 3, 6};
    static const double sq[4] = {1, 2, 3, 4}, sq2[4] = {7, 10, 15, 22};
    start();
    set_matrix(0, 2, 3, a);
    home("( 2nd 1 + 2nd 1 ) MATRX 6");
    const double t2[6] = {2, 8, 4, 10, 6, 12};
    check_matrix(ans(), 3, 2, t2, "([A]+[A])T");
    home("2nd 1 MATRX 6");
    check_matrix(ans(), 3, 2, t, "[A]T");
    set_matrix(1, 2, 2, sq);
    home("2nd 2");
    home("2nd (-) x^2");
    check_matrix(ans(), 2, 2, sq2, "Ans^2");
}

/* ---- Row operations (p. 6-8, 6-9) ------------------------------------------- */

static const double k_swap_a[9] = {5, 3, 1, 2, 0, 4, 3, 1, 2};

/* The MATRX menu and the Home line spell the row operations RowSwap(,
 * Row+(, *Row(, *Row+( (p. 6-2, 6-8), and MATH NUM 1 is Round( (p. 6-6). */
static void test_operation_names(void)
{
    static const char *const names[] = {"RowSwap(", "Row+(", "*Row(", "*Row+("};
    start();
    UiTest_Press("MATRX");
    const char *screen = UiTest_ScreenText();
    for (int i = 0; i < 4; i++) {
        char item[16];
        snprintf(item, sizeof item, "%d:%s", i + 1, names[i]);
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(screen, item), item);
    }
    UiTest_Press("CLEAR");
    for (int i = 0; i < 4; i++) {
        char keys[16];
        snprintf(keys, sizeof keys, "CLEAR MATRX %d", i + 1);
        UiTest_Press(keys);
        TEST_ASSERT_EQUAL_STRING(names[i], ExprEditor_GetBuf());
    }
    UiTest_Press("CLEAR MATH RIGHT 1");
    TEST_ASSERT_EQUAL_STRING("Round(", ExprEditor_GetBuf());
    UiTest_Press("CLEAR");
}

/* RowSwap([A],2,3) (p. 6-8); [A] itself doesn't change. */
static void test_rowswap(void)
{
    static const double swapped[9] = {5, 3, 1, 3, 1, 2, 2, 0, 4};
    start();
    set_matrix(0, 3, 3, k_swap_a);
    home("MATRX 1 2nd 1 ALPHA . 2 ALPHA . 3 )");
    check_matrix(ans(), 3, 3, swapped, "RowSwap([A],2,3)");
    check_matrix(mat(0), 3, 3, k_swap_a, "[A] unchanged");
}

/* Row+ adds row1 to row2 and stores in row2; *Row multiplies a row;
 * *Row+ adds scalar times row1 to row2 and stores in row2 (p. 6-9). */
static void test_row_add_and_multiply(void)
{
    static const double plus[9]  = {5, 3, 1, 7, 3, 5, 3, 1, 2};       /* row 2 += row 1 */
    static const double times[9] = {5, 3, 1, 2, 0, 4, 6, 2, 4};       /* row 3 *= 2 */
    static const double mplus[9] = {5, 3, 1, 2, 0, 4, -7, -5, 0};     /* row 3 += -2 row 1 */
    start();
    set_matrix(0, 3, 3, k_swap_a);
    home("MATRX 2 2nd 1 ALPHA . 1 ALPHA . 2 )");
    check_matrix(ans(), 3, 3, plus, "Row+([A],1,2)");
    home("MATRX 3 2 ALPHA . 2nd 1 ALPHA . 3 )");
    check_matrix(ans(), 3, 3, times, "*Row(2,[A],3)");
    home("MATRX 4 (-) 2 ALPHA . 2nd 1 ALPHA . 1 ALPHA . 3 )");
    check_matrix(ans(), 3, 3, mplus, "*Row+(-2,[A],1,3)");
}

/* Row numbers and scalars may be expressions (p. 6-8). */
static void test_row_arguments_are_expressions(void)
{
    static const double swapped[9] = {5, 3, 1, 3, 1, 2, 2, 0, 4};
    start();
    set_matrix(0, 3, 3, k_swap_a);
    home("MATRX 1 2nd 1 ALPHA . 1 + 1 ALPHA . 6 / 2 )");
    check_matrix(ans(), 3, 3, swapped, "RowSwap([A],1+1,6/2)");
}

/* ---- Elements (p. 6-10) ----------------------------------------------------- */

/* value->[A](r,c) stores one element, inside the dimensions; [A](r,c) and
 * Ans(r,c) read one. */
static void test_elements(void)
{
    static const double v[4] = {1, 2, 3, 4};
    start();
    set_matrix(0, 2, 2, v);
    home("2 + 3 STO 2nd 1 ( 2 ALPHA . 1 )");
    TEST_ASSERT_EQUAL_DOUBLE(5, mat(0)->data[1][0]);
    home("2nd 1 ( 2 ALPHA . 1 ) * 2nd 1 ( 1 ALPHA . 2 )");
    TEST_ASSERT_EQUAL_STRING("10", UiTest_LastResult());
    home("3 2nd 1");
    home("2nd (-) ( 2 ALPHA . 2 )");
    TEST_ASSERT_EQUAL_STRING("12", UiTest_LastResult());
    home_error("1 STO 2nd 1 ( 3 ALPHA . 1 )", "ERROR 16 INVALID");
}

/* After [A] ENTER, Ans is [A] (p. 6-5). */
static void test_ans_after_a_matrix_name(void)
{
    static const double v[4] = {1, 2, 3, 4}, doubled[4] = {2, 4, 3, 4};
    start();
    set_matrix(0, 2, 2, v);
    home("2nd 1");
    home("MATRX 3 2 ALPHA . 2nd (-) ALPHA . 1 )");
    check_matrix(ans(), 2, 2, doubled, "*Row(2,Ans,1) after [A]");
}

/* ---- Example: reducing a matrix (p. 6-12) ----------------------------------- */

static void test_reducing_a_matrix(void)
{
    static const double rref[8] = {1, 0, -1, -3, 0, 1, 2, 3};
    start();
    UiTest_Press("MATRX RIGHT 1 2 ENTER 4 ENTER "
                 "1 ENTER 2 ENTER 3 ENTER 3 ENTER 2 ENTER 3 ENTER 4 ENTER 3 ENTER 2nd CLEAR");
    static const double a[8] = {1, 2, 3, 3, 2, 3, 4, 3};
    check_matrix(mat(0), 2, 4, a, "[A] as entered");
    home("MATRX 4 (-) 2 ALPHA . 2nd 1 ALPHA . 1 ALPHA . 2 )");
    home("MATRX 3 (-) 1 ALPHA . 2nd (-) ALPHA . 2 )");
    home("MATRX 4 (-) 2 ALPHA . 2nd (-) ALPHA . 2 ALPHA . 1 )");
    check_matrix(ans(), 2, 4, rref, "reduced row echelon form");
}

void setUp(void) {}
void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_set_the_dimensions);
    RUN_TEST(test_accept_the_dimensions);
    RUN_TEST(test_dimension_up_to_six);
    RUN_TEST(test_entering_elements);
    RUN_TEST(test_typing_replaces_a_value);
    RUN_TEST(test_cursor_over_digits);
    RUN_TEST(test_enter_keeps_a_value_whole);
    RUN_TEST(test_leaving_the_edit_screen);
    RUN_TEST(test_clear_and_copy);
    RUN_TEST(test_ans_holds_a_matrix);
    RUN_TEST(test_wide_matrix_scrolls);
    RUN_TEST(test_math_functions);
    RUN_TEST(test_math_errors);
    RUN_TEST(test_one_temporary_matrix);
    RUN_TEST(test_temporary_used_again);
    RUN_TEST(test_operation_names);
    RUN_TEST(test_rowswap);
    RUN_TEST(test_row_add_and_multiply);
    RUN_TEST(test_row_arguments_are_expressions);
    RUN_TEST(test_elements);
    RUN_TEST(test_ans_after_a_matrix_name);
    RUN_TEST(test_reducing_a_matrix);
    return UNITY_END();
}
