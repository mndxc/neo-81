/**
 * @file    test_calc_store.c
 * @brief   Store instructions, "value->dest" (calc_store.h).
 */

#include "unity.h"
#include <string.h>
#include "calc_store.h"

static CalcContext_t ctx;
static double s_list[2][10];

static bool stat_set(bool y_list, int n, double value)
{
    if (n < 1 || n > 10) return false;
    s_list[y_list ? 1 : 0][n - 1] = value;
    return true;
}

static CalcResult_t run(const char *text) { return CalcStore_Execute(&ctx, text); }

static void test_find(void)
{
    TEST_ASSERT_NULL(CalcStore_Find("2+3"));
    TEST_ASSERT_NULL(CalcStore_Find("2>-3"));            /* a relation, not an arrow */
    const char *t = "A*3->A";
    TEST_ASSERT_EQUAL_PTR(t + 3, CalcStore_Find(t));
}

static void test_not_a_store_is_evaluate(void)
{
    CalcResult_t r = run("2+3");
    TEST_ASSERT_EQUAL(CALC_OK, r.error);
    TEST_ASSERT_EQUAL_DOUBLE(5.0, r.value);
}

static void test_variables(void)
{
    CalcResult_t r = run("2+3->A");
    TEST_ASSERT_EQUAL(CALC_OK, r.error);
    TEST_ASSERT_EQUAL_DOUBLE(5.0, r.value);
    TEST_ASSERT_EQUAL_DOUBLE(5.0, ctx.vars[0]);

    run("A*3->Z");
    TEST_ASSERT_EQUAL_DOUBLE(15.0, ctx.vars[25]);
    run("7->\xCE\xB8");                                   /* θ */
    TEST_ASSERT_EQUAL_DOUBLE(7.0, ctx.vars[CALC_VAR_THETA]);
}

static void test_store_does_not_change_ans(void)
{
    ctx.ans = 42.0;
    run("1->A");
    TEST_ASSERT_EQUAL_DOUBLE(42.0, ctx.ans);
}

static void test_matrix_element(void)
{
    CalcResult_t r = run("9->[B](2,3)");
    TEST_ASSERT_EQUAL(CALC_OK, r.error);
    TEST_ASSERT_FALSE(r.has_matrix);
    TEST_ASSERT_EQUAL_DOUBLE(9.0, ctx.matrices[1].data[1][2]);

    ctx.vars[8] = 1;                                     /* I */
    ctx.vars[9] = 2;                                     /* J */
    run("4->[A](I+1,J)");                                /* subscripts are expressions */
    TEST_ASSERT_EQUAL_DOUBLE(4.0, ctx.matrices[0].data[1][1]);
}

static void test_whole_matrix(void)
{
    CalcResult_t r = run("6->[C]");                       /* a number fills it */
    TEST_ASSERT_EQUAL(CALC_OK, r.error);
    TEST_ASSERT_TRUE(r.has_matrix);
    TEST_ASSERT_EQUAL_UINT8(2, r.matrix_idx);
    TEST_ASSERT_EQUAL_DOUBLE(6.0, ctx.matrices[2].data[2][2]);

    ctx.matrices[0].rows = 2;
    ctx.matrices[0].cols = 1;
    ctx.matrices[0].data[1][0] = 8.0;
    r = run("[A]->[B]");                                  /* a matrix copies with its size */
    TEST_ASSERT_EQUAL(CALC_OK, r.error);
    TEST_ASSERT_EQUAL_UINT8(2, ctx.matrices[1].rows);
    TEST_ASSERT_EQUAL_UINT8(1, ctx.matrices[1].cols);
    TEST_ASSERT_EQUAL_DOUBLE(8.0, ctx.matrices[1].data[1][0]);
}

static void test_lists(void)
{
    ctx.stat_set = stat_set;
    TEST_ASSERT_EQUAL(CALC_OK, run("3->{x}(2)").error);
    TEST_ASSERT_EQUAL(CALC_OK, run("4->{y}(1+1)").error);
    TEST_ASSERT_EQUAL_DOUBLE(3.0, s_list[0][1]);
    TEST_ASSERT_EQUAL_DOUBLE(4.0, s_list[1][1]);
    TEST_ASSERT_EQUAL(CALC_ERR_INVALID, run("1->{x}(11)").error);

    ctx.stat_set = NULL;                                  /* no STAT data to write to */
    TEST_ASSERT_EQUAL(CALC_ERR_INVALID, run("1->{x}(1)").error);
}

static void test_errors(void)
{
    static const struct { const char *text; CalcError_t error; } k[] = {
        { "->A",          CALC_ERR_SYNTAX },     /* nothing to store */
        { "2->",          CALC_ERR_SYNTAX },
        { "2->AB",        CALC_ERR_SYNTAX },
        { "2->a",         CALC_ERR_SYNTAX },
        { "2->[D]",       CALC_ERR_SYNTAX },
        { "2->[A](1)",    CALC_ERR_SYNTAX },     /* an element needs row and column */
        { "2->[A](1,2",   CALC_ERR_SYNTAX },
        { "2->[A](1,2)3", CALC_ERR_SYNTAX },
        { "2->[A](4,1)",  CALC_ERR_INVALID },    /* outside the 3×3 matrix */
        { "2->[A](0,1)",  CALC_ERR_INVALID },
        { "2->[A](1.5,1)",CALC_ERR_INVALID },
        { "[A]->B",       CALC_ERR_MATRIX_OP },  /* a matrix is not a number */
        { "[A]->[B](1,1)",CALC_ERR_MATRIX_OP },
        { "1/0->A",       CALC_ERR_DIV_ZERO },   /* the value's own error */
    };
    for (size_t i = 0; i < sizeof(k) / sizeof(k[0]); i++)
        TEST_ASSERT_EQUAL_MESSAGE(k[i].error, run(k[i].text).error, k[i].text);

    TEST_ASSERT_EQUAL_DOUBLE(0.0, ctx.vars[1]);           /* nothing stored by a failure */
}

/* Goto Error lands on the destination when it is the destination that is wrong. */
static void test_error_offsets(void)
{
    TEST_ASSERT_EQUAL_UINT16(6, run("12+3->Q9").error_offset);   /* "Q9" starts at byte 6 */

    /* An error inside a subscript points into the subscript ("Q+" is bytes 9-10). */
    CalcResult_t r = run("2->[A](1,Q+)");
    TEST_ASSERT_EQUAL(CALC_ERR_SYNTAX, r.error);
    TEST_ASSERT_TRUE(r.error_offset >= 9 && r.error_offset <= 11);
}

void setUp(void)
{
    CalcContext_Init(&ctx);
    memset(s_list, 0, sizeof(s_list));
}
void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_find);
    RUN_TEST(test_not_a_store_is_evaluate);
    RUN_TEST(test_variables);
    RUN_TEST(test_store_does_not_change_ans);
    RUN_TEST(test_matrix_element);
    RUN_TEST(test_whole_matrix);
    RUN_TEST(test_lists);
    RUN_TEST(test_errors);
    RUN_TEST(test_error_offsets);
    return UNITY_END();
}
