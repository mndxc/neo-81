/**
 * @file    test_param.c
 * @brief   Host-compiled unit tests for parametric equation preparation and evaluation.
 *
 * Exercises parse_param() and eval_param() from
 * calc_engine.c.  No LVGL, HAL, or RTOS dependencies — pure C.
 *
 * Build and run:
 *   cmake -S App/Tests -B build-tests && cmake --build build-tests
 *   ctest --test-dir build-tests -R param
 */

#include "unity.h"
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "calc_engine.h"
#include "calc_test_ctx.h"

#define NEAR(a, b) (fabs((double)(a) - (double)(b)) < 1e-4)

static void reset_state(void)
{
    for (int i = 0; i < 26; i++)
        CalcState_Get()->vars[i] = 0.0;
    CalcState_Get()->decimal_mode = 0;
}

/* =========================================================================
 * Group 1 — Prepare: T tokenised as MATH_VAR_T, not variable T
 * ====================================================================== */
static void test_prepare(void)
{
    ParsedExpr_t eq;

    /* Linear: T itself */
    CalcError_t err = parse_param("T", 0.0, &eq);
    TEST_ASSERT_TRUE_MESSAGE(err == CALC_OK, "prepare 'T' succeeds");
    TEST_ASSERT_TRUE_MESSAGE(eq.postfix.count > 0, "prepare 'T' emits tokens");

    /* Constant expression (no T) */
    err = parse_param("3+4", 0.0, &eq);
    TEST_ASSERT_TRUE_MESSAGE(err == CALC_OK, "prepare '3+4' succeeds");

    /* Trig of T */
    err = parse_param("sin(T)", 0.0, &eq);
    TEST_ASSERT_TRUE_MESSAGE(err == CALC_OK, "prepare 'sin(T)' succeeds");

    /* Invalid expression — unmatched ')' is still a hard SY error */
    err = parse_param(")1+2", 0.0, &eq);
    TEST_ASSERT_TRUE_MESSAGE(err != CALC_OK, "prepare ')1+2' fails (unmatched close paren)");

    /* Implicit multiply: 2T */
    err = parse_param("2T", 0.0, &eq);
    TEST_ASSERT_TRUE_MESSAGE(err == CALC_OK, "prepare '2T' succeeds (implicit mul)");
}

/* =========================================================================
 * Group 2 — Eval: T substituted correctly
 * ====================================================================== */
static void test_eval_linear(void)
{
    ParsedExpr_t eq;

    parse_param("T", 0.0, &eq);

    CalcResult_t r;

    r = eval_param(&eq, 0.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "T at t=0 → 0");

    r = eval_param(&eq, 1.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.0), "T at t=1 → 1");

    r = eval_param(&eq, -3.14, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, -3.14), "T at t=-3.14 → -3.14");

    r = eval_param(&eq, 100.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 100.0), "T at t=100 → 100");
}

/* =========================================================================
 * Group 3 — Eval: circle parametric (cos(T), sin(T))
 * ====================================================================== */
static void test_eval_circle(void)
{
    ParsedExpr_t eq_x, eq_y;

    parse_param("cos(T)", 0.0, &eq_x);
    parse_param("sin(T)", 0.0, &eq_y);

    CalcResult_t rx, ry;

    /* t=0: (1, 0) */
    rx = eval_param(&eq_x, 0.0, false);
    ry = eval_param(&eq_y, 0.0, false);
    TEST_ASSERT_TRUE_MESSAGE(rx.error == CALC_OK && NEAR(rx.value, 1.0), "cos(0)=1");
    TEST_ASSERT_TRUE_MESSAGE(ry.error == CALC_OK && NEAR(ry.value, 0.0), "sin(0)=0");

    /* t=π/2: (0, 1) */
    double pi2 = (double)(M_PI / 2.0);
    rx         = eval_param(&eq_x, pi2, false);
    ry         = eval_param(&eq_y, pi2, false);
    TEST_ASSERT_TRUE_MESSAGE(rx.error == CALC_OK && NEAR(rx.value, 0.0), "cos(π/2)≈0");
    TEST_ASSERT_TRUE_MESSAGE(ry.error == CALC_OK && NEAR(ry.value, 1.0), "sin(π/2)=1");

    /* t=π: (-1, 0) */
    double pi = (double)M_PI;
    rx        = eval_param(&eq_x, pi, false);
    ry        = eval_param(&eq_y, pi, false);
    TEST_ASSERT_TRUE_MESSAGE(rx.error == CALC_OK && NEAR(rx.value, -1.0), "cos(π)=-1");
    TEST_ASSERT_TRUE_MESSAGE(ry.error == CALC_OK && NEAR(ry.value, 0.0), "sin(π)≈0");

    /* Identity: cos²(T)+sin²(T)=1 at arbitrary t */
    double t      = 1.23;
    rx            = eval_param(&eq_x, t, false);
    ry            = eval_param(&eq_y, t, false);
    double sq_sum = rx.value * rx.value + ry.value * ry.value;
    TEST_ASSERT_TRUE_MESSAGE(rx.error == CALC_OK && ry.error == CALC_OK && NEAR(sq_sum, 1.0),
                             "cos²(t)+sin²(t)=1 for t=1.23");
}

/* =========================================================================
 * Group 4 — Eval: scaled and offset (2T+1)
 * ====================================================================== */
static void test_eval_linear_scaled(void)
{
    ParsedExpr_t eq;

    parse_param("2T+1", 0.0, &eq);

    CalcResult_t r;

    r = eval_param(&eq, 0.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.0), "2*0+1=1");

    r = eval_param(&eq, 3.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 7.0), "2*3+1=7");

    r = eval_param(&eq, -1.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, -1.0), "2*(-1)+1=-1");
}

/* =========================================================================
 * Group 5 — T does not clobber stored variable 'T'
 * ====================================================================== */
static void test_t_var_independence(void)
{
    /* Set the stored T variable to a known value */
    CalcState_Get()->vars['T' - 'A'] = 999.0;

    ParsedExpr_t eq;
    parse_param("T", 0.0, &eq);

    /* Eval with t_val=5 — should use 5, not 999 */
    CalcResult_t r = eval_param(&eq, 5.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 5.0),
                             "T resolves to t_val=5, ignores stored vars['T'-'A']=999");

    /* Stored variable should be unchanged */
    TEST_ASSERT_TRUE_MESSAGE(NEAR(CalcState_Get()->vars['T' - 'A'], 999.0),
                             "vars['T'-'A'] unchanged after eval");

    CalcState_Get()->vars['T' - 'A'] = 0.0;
}

/* =========================================================================
 * Group 6 — X variable still works inside parametric equation
 * ====================================================================== */
static void test_x_in_param(void)
{
    CalcState_Get()->vars['X' - 'A'] = 4.0;

    ParsedExpr_t eq;
    /* Expression: T + X  — T is substituted by t_val; X from CalcState_Get()->vars */
    parse_param("T+X", 0.0, &eq);

    CalcResult_t r = eval_param(&eq, 2.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 6.0),
                             "T+X at t=2, X=4 → 6");

    CalcState_Get()->vars['X' - 'A'] = 0.0;
}

/* =========================================================================
 * Group 7 — Degrees mode for trig of T
 * ====================================================================== */
static void test_degrees_mode(void)
{
    ParsedExpr_t eq;

    parse_param("sin(T)", 0.0, &eq);

    /* sin(90°) = 1 in degrees mode */
    CalcResult_t r = eval_param(&eq, 90.0, true);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.0), "sin(90°)=1 in degrees mode");

    /* sin(90) in radians ≈ 0.8940 */
    r = eval_param(&eq, 90.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, sin(90.0)), "sin(90 rad) in radians mode");
}

/* =========================================================================
 * Group 8 — Constant expression (no T) behaves like normal expression
 * ====================================================================== */
static void test_constant_expr(void)
{
    ParsedExpr_t eq;

    parse_param("3*4", 0.0, &eq);

    /* t_val is irrelevant for a constant */
    CalcResult_t r = eval_param(&eq, 99.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 12.0),
                             "3*4=12 regardless of t_val");
}

/* tan, tanh in a parametric equation: their 't' is not the variable T. */
static void test_functions_starting_with_t(void)
{
    ParsedExpr_t eq;
    parse_param("tan(T)", 0.0, &eq);
    CalcResult_t r = eval_param(&eq, 1.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, tan(1.0)), "tan(T) at T=1");
    parse_param("tanh(T)", 0.0, &eq);
    r = eval_param(&eq, 1.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, tanh(1.0)), "tanh(T) at T=1");
}

/* =========================================================================
 * Group 9 — Error propagation
 * ====================================================================== */
static void test_error_propagation(void)
{
    ParsedExpr_t eq;

    /* sqrt of a negative T value at runtime.
     * Use the Unicode √ glyph (\xE2\x88\x9A) — the tokenizer maps this to
     * MATH_FUNC_SQRT; the ASCII string "sqrt" is not in the function table. */
    parse_param("\xE2\x88\x9A(T)", 0.0, &eq);
    CalcResult_t r = eval_param(&eq, -1.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error != CALC_OK, "sqrt(-1) \xe2\x86\x92 error at eval time");

    /* Division by zero via T */
    parse_param("1/T", 0.0, &eq);
    r = eval_param(&eq, 0.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error != CALC_OK, "1/0 → error at eval time");
}

/* =========================================================================
 * main
 * ====================================================================== */
void setUp(void)
{
    CalcContext_Init(CalcState_Get());   /* a fresh calculator for every test */
    reset_state();
}

void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_prepare);
    RUN_TEST(test_eval_linear);
    RUN_TEST(test_eval_circle);
    RUN_TEST(test_eval_linear_scaled);
    RUN_TEST(test_t_var_independence);
    RUN_TEST(test_x_in_param);
    RUN_TEST(test_degrees_mode);
    RUN_TEST(test_constant_expr);
    RUN_TEST(test_functions_starting_with_t);
    RUN_TEST(test_error_propagation);
    return UNITY_END();
}
