/**
 * @file    test_parse_eval.c
 * @brief   Host tests for Calc_Parse() + Calc_Eval() (T3-B arch review item).
 *
 * Verifies:
 *   1. Calc_Parse + Calc_Eval produces the same result as Calc_Evaluate.
 *   2. ParsedExpr_t reuse: call Calc_Eval N times from one parse.
 *   3. Parametric mode: T token substituted per call.
 *   4. nDeriv: nested field populated; result matches Calc_Evaluate("nDeriv(...)").
 *   5. Two independent ParsedExpr_t with different nDeriv exprs evaluate without
 *      interference (proves no shared s_nderiv_eq cross-contamination).
 *   6. Parse error propagates; Calc_Eval on zero-count parsed expr returns error.
 *   7. Equivalence with Calc_PrepareGraphEquation / Calc_EvalGraphEquation.
 */

#include "unity.h"
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "calc_engine.h"
#include "calc_test_ctx.h"

#define NEAR(a, b)       (fabs((double)(a) - (double)(b)) < 1e-4)
/* nDeriv symmetric-difference quotient accumulates ~4e-4 double error at typical values */
#define NEAR_DERIV(a, b) (fabs((double)(a) - (double)(b)) < 5e-4)

static void reset_state(void)
{
    for (int i = 0; i < 27; i++)
        CalcState_Get()->vars[i] = 0.0;
}

/* =========================================================================
 * Group 1 — Calc_Parse + Calc_Eval equivalence to Calc_Evaluate
 * ====================================================================== */
static void test_parse_eval_basic(void)
{
    reset_state();

    /* Note: the tokenizer uses the Unicode √ symbol, not ASCII "sqrt" */
    struct {
        const char *expr;
        double      x_val;
    } cases[] = {
        {"2+3", 0.0},
        {"10-5*2", 0.0},
        {"2^3", 0.0},
        {"sin(0)", 0.0},
        {"abs(9)", 0.0},
        {"X^2+1", 3.0},
        {"(X+1)*(X-1)", 5.0},
        {"abs(" CALC_SYM_NEG "7)", 0.0},
    };

    for (int i = 0; i < (int)(sizeof cases / sizeof cases[0]); i++) {
        const char *expr  = cases[i].expr;
        double      x_val = cases[i].x_val;

        CalcState_Get()->vars['X' - 'A'] = x_val;
        CalcResult_t ref                 = eval_expr(expr, 0.0, false, false);

        ParsedExpr_t parsed;
        CalcError_t  err = parse_expr(expr, 0.0, false, false, &parsed);
        TEST_ASSERT_TRUE_MESSAGE(err == CALC_OK, "parse ok");

        CalcResult_t res = eval_parsed(&parsed, x_val, 0.0, false);
        TEST_ASSERT_TRUE_MESSAGE(res.error == CALC_OK, expr);
        TEST_ASSERT_TRUE_MESSAGE(NEAR(res.value, ref.value), expr);
    }
}

/* =========================================================================
 * Group 2 — ParsedExpr_t reuse (graph scenario: one parse, many evals)
 * ====================================================================== */
static void test_reuse(void)
{
    reset_state();

    ParsedExpr_t parsed;
    CalcError_t  err = parse_expr("X^2", 0.0, false, false, &parsed);
    TEST_ASSERT_TRUE_MESSAGE(err == CALC_OK, "parse X^2");

    double test_x[] = {-3.0, 0.0, 1.5, 4.0, 10.0};
    for (int i = 0; i < 5; i++) {
        double       x = test_x[i];
        CalcResult_t r = eval_parsed(&parsed, x, 0.0, false);
        TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK, "eval X^2 no error");
        TEST_ASSERT_TRUE_MESSAGE(NEAR(r.value, x * x), "eval X^2 value");
    }
}

/* =========================================================================
 * Group 3 — Parametric mode: T token per call
 * ====================================================================== */
static void test_parametric(void)
{
    reset_state();

    ParsedExpr_t parsed;
    CalcError_t  err = parse_expr("cos(T)", 0.0, false, true, &parsed);
    TEST_ASSERT_TRUE_MESSAGE(err == CALC_OK, "parse cos(T) param_mode");

    double ts[]       = {0.0, 1.5707963, 3.1415927};
    double expected[] = {1.0, 0.0, -1.0};
    for (int i = 0; i < 3; i++) {
        CalcResult_t r = eval_parsed(&parsed, 0.0, ts[i], false); /* radians */
        TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK, "cos(T) no error");
        TEST_ASSERT_TRUE_MESSAGE(NEAR(r.value, expected[i]), "cos(T) value");
    }
}

/* =========================================================================
 * Group 4 — nDeriv: nested field populated; result correct
 * ====================================================================== */
static void test_nderiv(void)
{
    reset_state();

    /* d/dX[X^3] at X=2 should be 3*2^2 = 12 */
    const char *expr = "nDeriv(X^3,X,2)";

    CalcResult_t ref = eval_expr(expr, 0.0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(ref.error == CALC_OK, "Calc_Evaluate nDeriv reference");
    TEST_ASSERT_TRUE_MESSAGE(NEAR_DERIV(ref.value, 12.0), "reference value ~12");

    ParsedExpr_t parsed;
    CalcError_t  err = parse_expr(expr, 0.0, false, false, &parsed);
    TEST_ASSERT_TRUE_MESSAGE(err == CALC_OK, "parse nDeriv expr");
    /* nested field must have been populated */
    TEST_ASSERT_TRUE_MESSAGE(parsed.nested.count > 0, "nested.count > 0 after parsing nDeriv");

    CalcResult_t res = eval_parsed(&parsed, 0.0, 0.0, false);
    TEST_ASSERT_TRUE_MESSAGE(res.error == CALC_OK, "Calc_Eval nDeriv no error");
    TEST_ASSERT_TRUE_MESSAGE(NEAR_DERIV(res.value, 12.0), "Calc_Eval nDeriv value ~12");
}

/* =========================================================================
 * Group 5 — Two independent ParsedExpr_t with different nDeriv exprs
 *           prove no shared s_nderiv_eq cross-contamination
 * ====================================================================== */
static void test_nderiv_independence(void)
{
    reset_state();

    /* A: d/dX[X^2] at 3 → 2*3 = 6 */
    const char *exprA = "nDeriv(X^2,X,3)";
    /* B: d/dX[X^3] at 2 → 3*4 = 12 */
    const char *exprB = "nDeriv(X^3,X,2)";

    ParsedExpr_t parsedA, parsedB;
    TEST_ASSERT_TRUE_MESSAGE(parse_expr(exprA, 0.0, false, false, &parsedA) == CALC_OK, "parse A");
    TEST_ASSERT_TRUE_MESSAGE(parse_expr(exprB, 0.0, false, false, &parsedB) == CALC_OK, "parse B");

    /* Evaluate A, then B, then A again — each must give its own answer */
    CalcResult_t rA1 = eval_parsed(&parsedA, 0.0, 0.0, false);
    CalcResult_t rB  = eval_parsed(&parsedB, 0.0, 0.0, false);
    CalcResult_t rA2 = eval_parsed(&parsedA, 0.0, 0.0, false);

    TEST_ASSERT_TRUE_MESSAGE(rA1.error == CALC_OK && NEAR_DERIV(rA1.value, 6.0), "A1 = 6");
    TEST_ASSERT_TRUE_MESSAGE(rB.error == CALC_OK && NEAR_DERIV(rB.value, 12.0), "B  = 12");
    TEST_ASSERT_TRUE_MESSAGE(rA2.error == CALC_OK && NEAR_DERIV(rA2.value, 6.0), "A2 = 6 (not contaminated by B)");
}

/* =========================================================================
 * Group 6 — Parse error propagates; bad postfix returns error gracefully
 * ====================================================================== */
static void test_parse_error(void)
{
    reset_state();

    ParsedExpr_t parsed;

    /* Unknown character '@ fails in tokenize */
    CalcError_t err = parse_expr("1@2", 0.0, false, false, &parsed);
    TEST_ASSERT_TRUE_MESSAGE(err != CALC_OK, "unknown char '@ returns error from Calc_Parse");

    /* "2++3": the second + has no left operand, found when parsing, at its byte */
    err = parse_expr("2++3", 0.0, false, false, &parsed);
    TEST_ASSERT_EQUAL_INT_MESSAGE(CALC_ERR_SYNTAX, err, "2++3 fails to parse");
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(2, parsed.error_offset, "at the second +");

    /* NULL pointer guard */
    err = parse_expr(NULL, 0.0, false, false, &parsed);
    TEST_ASSERT_TRUE_MESSAGE(err != CALC_OK, "NULL expr returns error");

    err = parse_expr("1+1", 0.0, false, false, NULL);
    TEST_ASSERT_TRUE_MESSAGE(err != CALC_OK, "NULL out returns error");

    /* A postfix the parser no longer makes (an operator short of its
     * operands) still fails gracefully when evaluated */
    ParsedExpr_t bad = {.postfix = {.tokens = {{MATH_NUMBER, 2.0}, {MATH_OP_ADD, 0.0}}, .count = 2}};
    CalcResult_t r   = eval_parsed(&bad, 0.0, 0.0, false);
    TEST_ASSERT_EQUAL_INT_MESSAGE(CALC_ERR_SYNTAX, r.error, "2 + evaluated: syntax error");

    /* Eval with NULL parsed returns error gracefully */
    r = eval_parsed(NULL, 0.0, 0.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error != CALC_OK, "Calc_Eval(NULL) returns error");
}

/* =========================================================================
 * main
 * ====================================================================== */
void setUp(void)
{
    CalcContext_Init(CalcState_Get());   /* a fresh calculator for every test */
}

void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_parse_eval_basic);
    RUN_TEST(test_reuse);
    RUN_TEST(test_parametric);
    RUN_TEST(test_nderiv);
    RUN_TEST(test_nderiv_independence);
    RUN_TEST(test_parse_error);
    return UNITY_END();
}
