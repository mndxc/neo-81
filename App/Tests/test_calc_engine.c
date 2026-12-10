/**
 * @file    test_calc_engine.c
 * @brief   Host-compiled unit tests for the calc_engine module.
 *
 * Build and run (no ARM toolchain required):
 *   cmake -S App/Tests -B build/tests
 *   cmake --build build/tests
 *   ./build/tests/test_calc_engine
 *
 * Returns 0 on all pass, 1 on any failure.
 */

#include "unity.h"
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include "calc_engine.h"
#include "calc_engine_internal.h"
#include "calc_test_ctx.h"

/* Near-equality with 1e-4 tolerance for double results. */
#define NEAR(a, b) (fabs((double)(a) - (double)(b)) < 1e-4)

/* -------------------------------------------------------------------------
 * Helper: reset all variables and matrices to zero/default before a group.
 * ---------------------------------------------------------------------- */
static void reset_state(void)
{
    for (int i = 0; i < 26; i++)
        CalcState_Get()->vars[i] = 0.0;
    for (int m = 0; m < CALC_MATRIX_COUNT; m++) {
        CalcState_Get()->matrices[m].rows = 3;
        CalcState_Get()->matrices[m].cols = 3;
        for (int r = 0; r < CALC_MATRIX_MAX_DIM; r++)
            for (int c = 0; c < CALC_MATRIX_MAX_DIM; c++)
                CalcState_Get()->matrices[m].data[r][c] = 0.0;
    }
    CalcState_Get()->decimal_mode = 0;
    CalcState_Get()->notation     = 0;
}

/* =========================================================================
 * Group 1 — Basic arithmetic
 * ====================================================================== */

/* Invariants:
 *   - Operator precedence: ^ > * = / > + = -; left-associative for equal precedence.
 *   - Addition and multiplication of small integers must be exact.
 *   - NOT tested: operator chaining with parentheses (Group 3), arithmetic overflow.      */
static void test_arithmetic(void)
{
    CalcResult_t r;

    r = eval_expr("2+2", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 4.0, "2+2=4");

    /* Operator precedence: mul before add */
    r = eval_expr("10-5*2", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 0.0, "10-5*2=0 (mul before sub)");

    r = eval_expr("2+3*4", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 14.0, "2+3*4=14 (mul before add)");

    /* Power before mul */
    r = eval_expr("2*3^2", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 18.0, "2*3^2=18 (pow before mul)");

    r = eval_expr("2^3", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 8.0, "2^3=8");

    r = eval_expr("9/3", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 3.0, "9/3=3");

    r = eval_expr("7/2", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 3.5), "7/2=3.5");

    r = eval_expr("1+2+3+4", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 10.0, "1+2+3+4=10");
}

/* =========================================================================
 * Group 2 — Negative numbers and unary minus
 * ====================================================================== */

/* Invariants:
 *   - TI-81 convention: unary minus has lower precedence than ^, so -3^2 = -9, not 9.
 *   - '-' after '^' and before a digit or '.' is tokenized as a negative literal, not
 *     binary subtraction (docs/GOTCHAS.md #10); e.g. 2^-3 = 0.125.
 *   - (-3)^2 = 9 because the parenthesis changes the base before ^ is applied.
 *   - NOT tested: double negation (--), unary minus applied to a function result.         */
static void test_negation(void)
{
    CalcResult_t r;

    r = eval_expr(CALC_SYM_NEG "3", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == -3.0, "-3=-3");

    /* TI-81 convention: unary minus has lower precedence than ^ */
    r = eval_expr(CALC_SYM_NEG "3^2", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == -9.0, "-3^2=-9 (TI precedence)");

    /* Critical tokenizer edge case: '-' after '^' before digit is a negative literal */
    r = eval_expr("2^" CALC_SYM_NEG "3", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.125), "2^-3=0.125");

    /* Parenthesised negative base — (-3)^2 should be 9 */
    r = eval_expr("(" CALC_SYM_NEG "3)^2", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 9.0, "(-3)^2=9");

    /* Unary minus after a binary operator */
    r = eval_expr("3*" CALC_SYM_NEG "2", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == -6.0, "3*-2=-6");
}

/* =========================================================================
 * Group 3 — Parentheses and nesting
 * ====================================================================== */

/* Invariants:
 *   - Parenthesized sub-expressions evaluate before outer operators (standard math order).
 *   - Unclosed '(' before end-of-expression is treated as closed (TI-81 implicit close).
 *   - NOT tested: mismatched close-before-open (covered in Group 12 error cases).         */
static void test_parentheses(void)
{
    CalcResult_t r;

    r = eval_expr("(2+3)*4", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 20.0, "(2+3)*4=20");

    r = eval_expr("2*(3+4)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 14.0, "2*(3+4)=14");

    r = eval_expr("((2+3))*4", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 20.0, "((2+3))*4=20 (double parens)");

    r = eval_expr("2*(3*(4+1))", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 30.0, "2*(3*(4+1))=30 (nested)");
}

/* =========================================================================
 * Group 4 — Trig functions (radians)
 * ====================================================================== */

/* Invariants:
 *   - All trig functions interpret their argument in radians when degree_mode=false.
 *   - Standard identities hold within NEAR tolerance (1e-4): sin(0)=0, cos(0)=1, sin(π/2)=1.
 *   - Inverse trig results are in radians; asin(1)=π/2, acos(1)=0, atan(1)=π/4.
 *   - NOT tested: values near discontinuity (tan(π/2)), negative inputs to inverse trig. */
static void test_trig_radians(void)
{
    CalcResult_t r;

    r = eval_expr("sin(0)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "sin(0)=0");

    r = eval_expr("cos(0)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.0), "cos(0)=1");

    r = eval_expr("tan(0)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "tan(0)=0");

    /* sin(π/2) ≈ 1, cos(π/2) ≈ 0, tan(π/4) ≈ 1 */
    r = eval_expr("sin(1.5707963)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.0), "sin(pi/2)~1");

    r = eval_expr("cos(1.5707963)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "cos(pi/2)~0");

    r = eval_expr("tan(0.7853982)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.0), "tan(pi/4)~1");

    r = eval_expr("asin(1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, (double)M_PI / 2.0), "asin(1)~pi/2");

    r = eval_expr("acos(1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "acos(1)~0");

    r = eval_expr("atan(1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, (double)M_PI / 4.0), "atan(1)~pi/4");
}

/* =========================================================================
 * Group 5 — Trig functions (degrees)
 * ====================================================================== */

/* Invariants:
 *   - Trig functions convert input from degrees to radians internally when degree_mode=true.
 *   - sin(90°)=1, cos(180°)=-1, tan(45°)=1 are exact cardinal-angle values.
 *   - Inverse trig returns values in degrees: asin(1)=90, acos(-1)=180.
 *   - NOT tested: identities at non-cardinal angles, inverse trig in both modes same session. */
static void test_trig_degrees(void)
{
    CalcResult_t r;

    r = eval_expr("sin(90)", 0, false, true);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.0), "sin(90deg)=1");

    r = eval_expr("cos(180)", 0, false, true);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, -1.0), "cos(180deg)=-1");

    r = eval_expr("tan(45)", 0, false, true);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.0), "tan(45deg)=1");

    r = eval_expr("asin(1)", 0, false, true);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 90.0), "asin(1)=90 in degrees");

    r = eval_expr("acos(" CALC_SYM_NEG "1)", 0, false, true);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 180.0), "acos(-1)=180 in degrees");
}

/* =========================================================================
 * Group 5b — Hyperbolic functions
 * ====================================================================== */

/* Invariants:
 *   - Hyperbolic functions are keyword-matched; 'sinh' must not tokenize as 'sin'+'h'
 *     (prefix-order guard in cmd_table[] — an architecture-review fix).
 *   - Inverse hyperbolics are round-trippable: asinh(sinh(1)) ≈ 1.
 *   - Domain errors: acosh(<1), atanh(±1) return CALC_ERR_DOMAIN.
 *   - NOT tested: large-argument overflow (sinh(1000)), negative domain for acosh.         */
static void test_hyp_functions(void)
{
    CalcResult_t r;

    r = eval_expr("sinh(0)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "sinh(0)=0");

    r = eval_expr("cosh(0)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.0), "cosh(0)=1");

    r = eval_expr("tanh(0)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "tanh(0)=0");

    r = eval_expr("sinh(1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.17520), "sinh(1)~1.17520");

    r = eval_expr("cosh(1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.54308), "cosh(1)~1.54308");

    r = eval_expr("tanh(1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.76159), "tanh(1)~0.76159");

    /* Inverse hyperbolic */
    r = eval_expr("asinh(0)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "asinh(0)=0");

    r = eval_expr("asinh(1.17520)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.0), "asinh(sinh(1))~1");

    r = eval_expr("acosh(1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "acosh(1)=0");

    r = eval_expr("acosh(1.54308)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.0), "acosh(cosh(1))~1");

    r = eval_expr("atanh(0)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "atanh(0)=0");

    r = eval_expr("atanh(0.76159)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.0), "atanh(tanh(1))~1");

    /* Domain errors */
    r = eval_expr("acosh(0.5)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_DOMAIN, "acosh(0.5) domain error");

    r = eval_expr("atanh(1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_DOMAIN, "atanh(1) domain error");

    r = eval_expr("atanh(" CALC_SYM_NEG "1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_DOMAIN, "atanh(-1) domain error");

    /* HYP menu insert strings (engine receives asinh/acosh/atanh keywords) */
    r = eval_expr("asinh(1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.88137), "asinh(1)~0.88137");

    /* sinh not confused with sin via keyword table prefix ordering */
    r = eval_expr("sin(0)+sinh(1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.17520), "sin(0)+sinh(1)~sinh(1)");
}

/* =========================================================================
 * Group 6 — Math functions
 * ====================================================================== */

/* Invariants:
 *   - sqrt is tokenized via the √ UTF-8 glyph (U+221A, 3 bytes), not the ASCII "sqrt" keyword.
 *   - iPart truncates toward zero (not floor); fPart preserves sign; int() is floor.
 *   - Round(x, n): n is the number of decimal places; Round(3.7,0) = 4.
 *   - NOT tested: round on negative values with half-rounding ambiguity.                  */
static void test_math_functions(void)
{
    CalcResult_t r;

    /* sqrt is tokenized only via the √ glyph (U+221A = \xE2\x88\x9A) */
    r = eval_expr("\xE2\x88\x9A(9)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 3.0), "sqrt(9)=3");

    r = eval_expr("\xE2\x88\x9A(2)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.41421), "sqrt(2)~1.41421");

    r = eval_expr("abs(" CALC_SYM_NEG "5)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 5.0, "abs(-5)=5");

    r = eval_expr("abs(3)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 3.0, "abs(3)=3");

    r = eval_expr("ln(1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "ln(1)=0");

    /* ln(e^1) = 1 — use exp(1) as e */
    r = eval_expr("ln(exp(1))", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.0), "ln(exp(1))=1");

    r = eval_expr("log(100)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 2.0), "log(100)=2");

    r = eval_expr("log(1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "log(1)=0");

    /* Round(value, #decimals) — 2-argument form */
    r = eval_expr("Round(3.7,0)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 4.0, "Round(3.7,0)=4");

    r = eval_expr("Round(3.14159,2)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 3.14), "Round(3.14159,2)=3.14");

    /* iPart = truncate toward zero */
    r = eval_expr("iPart(3.7)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 3.0, "iPart(3.7)=3");

    r = eval_expr("iPart(" CALC_SYM_NEG "3.7)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == -3.0, "iPart(-3.7)=-3 (toward zero)");

    /* fPart = fractional part, preserves sign */
    r = eval_expr("fPart(3.7)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.7), "fPart(3.7)~0.7");

    r = eval_expr("fPart(" CALC_SYM_NEG "3.7)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, -0.7), "fPart(-3.7)~-0.7");

    /* int = floor */
    r = eval_expr("int(3.7)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 3.0, "int(3.7)=3 (floor)");

    r = eval_expr("int(" CALC_SYM_NEG "3.7)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == -4.0, "int(-3.7)=-4 (floor, not truncate)");
}

/* =========================================================================
 * Group 7 — TEST comparison operators
 * UTF-8: ≠=\xE2\x89\xA0  ≥=\xE2\x89\xA5  ≤=\xE2\x89\xA4
 * ====================================================================== */

/* Invariants:
 *   - All six operators (=, ≠, <, >, ≤, ≥) return 1.0 (true) or 0.0 (false).
 *   - Non-ASCII operators are multi-byte UTF-8 tokens; the tokenizer must not confuse them.
 *   - NOT tested: chained comparisons (1<2<3), comparison of matrix operands.             */
static void test_comparison_operators(void)
{
    CalcResult_t r;

    /* = */
    r = eval_expr("1=1", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 1.0, "1=1 → 1");

    r = eval_expr("1=2", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 0.0, "1=2 → 0");

    /* ≠ (U+2260 = \xE2\x89\xA0) */
    r = eval_expr("2\xE2\x89\xA0"
                  "1",
                  0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 1.0, "neq: 2!=1 → 1");

    r = eval_expr("1\xE2\x89\xA0"
                  "1",
                  0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 0.0, "neq: 1!=1 → 0");

    /* > */
    r = eval_expr("3>2", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 1.0, "gt: 3>2 → 1");

    r = eval_expr("2>3", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 0.0, "gt: 2>3 → 0");

    /* ≥ (U+2265 = \xE2\x89\xA5) */
    r = eval_expr("3\xE2\x89\xA5"
                  "3",
                  0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 1.0, "gte: 3>=3 → 1");

    r = eval_expr("2\xE2\x89\xA5"
                  "3",
                  0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 0.0, "gte: 2>=3 → 0");

    /* < */
    r = eval_expr("2<3", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 1.0, "lt: 2<3 → 1");

    r = eval_expr("3<2", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 0.0, "lt: 3<2 → 0");

    /* ≤ (U+2264 = \xE2\x89\xA4) */
    r = eval_expr("3\xE2\x89\xA4"
                  "3",
                  0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 1.0, "lte: 3<=3 → 1");

    r = eval_expr("4\xE2\x89\xA4"
                  "3",
                  0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 0.0, "lte: 4<=3 → 0");
}

/* =========================================================================
 * Group 8 — Probability functions (nPr, nCr)
 * ====================================================================== */

/* Invariants:
 *   - nPr and nCr use standard combinatorics formulas; results are exact for small integers.
 *   - r > n is CALC_ERR_DOMAIN for both nPr and nCr; r == n is valid (= 1).
 *   - NOT tested: non-integer n or r (double input), large factorials near double precision limit. */
static void test_probability(void)
{
    CalcResult_t r;

    /* P(5,2) = 5!/3! = 20 */
    r = eval_expr("5 nPr 2", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 20.0, "5 nPr 2 = 20");

    /* C(5,2) = 10 */
    r = eval_expr("5 nCr 2", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 10.0, "5 nCr 2 = 10");

    r = eval_expr("1 nPr 1", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 1.0, "1 nPr 1 = 1");

    r = eval_expr("5 nCr 0", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 1.0, "5 nCr 0 = 1");

    r = eval_expr("5 nCr 5", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 1.0, "5 nCr 5 = 1");

    /* n < r → domain error */
    r = eval_expr("2 nPr 5", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_DOMAIN, "2 nPr 5 → DOMAIN error");
}

/* =========================================================================
 * Group 9 — ANS substitution
 * ====================================================================== */

/* Invariants:
 *   - ANS is a parameter passed to Calc_Evaluate, not a mutable global read by the engine.
 *   - ANS is substituted at evaluation time, enabling ANS+1, ANS*2, etc.
 *   - NOT tested: ANS combined with variable substitution, ANS holding a matrix result.   */
static void test_ans_substitution(void)
{
    CalcResult_t r;

    r = eval_expr("Ans", 42.0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 42.0, "Ans → 42");

    r = eval_expr("Ans+1", 42.0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 43.0, "Ans+1 → 43");

    r = eval_expr("Ans*2", 42.0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 84.0, "Ans*2 → 84");

    r = eval_expr("Ans^2", 3.0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 9.0, "Ans^2 → 9 (ans=3)");
}

/* =========================================================================
 * Group 10 — Variable substitution (A–Z)
 * ====================================================================== */

/* Invariants:
 *   - Variables are indexed as CalcState_Get()->vars['A'-'A'] through CalcState_Get()->vars['Z'-'A'].
 *   - Variable values persist across Calc_Evaluate calls (global state, not reset per eval).
 *   - NOT tested: theta variable, variable inside a function argument list.                */
static void test_variables(void)
{
    CalcResult_t r;

    CalcState_Get()->vars['A' - 'A'] = 5.0;
    r                                = eval_expr("A", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 5.0, "A → 5");

    r = eval_expr("A+3", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 8.0, "A+3 → 8");

    r = eval_expr("A*A", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 25.0, "A*A → 25");

    CalcState_Get()->vars['X' - 'A'] = 2.0;
    r                                = eval_expr("X^2", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 4.0, "X^2 → 4 (X=2)");
}

/* =========================================================================
 * Group 11 — Calc_EvaluateAt(graphing x-substitution)
 * ====================================================================== */

/* Invariants:
 *   - Calc_EvaluateAt temporarily overrides CalcState_Get()->vars['X'-'A'] for the duration of the call.
 *   - The override does not persist after the call returns.
 *   - NOT tested: Y1–Y4 equation references that themselves contain X.                    */
static void test_evaluate_at(void)
{
    CalcResult_t r;

    r = eval_at("2*X+1", 3.0, 0.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 7.0), "2*X+1 at x=3 → 7");

    r = eval_at("X^2", 4.0, 0.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 16.0), "X^2 at x=4 → 16");

    r = eval_at("sin(X)", 0.0, 0.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "sin(X) at x=0 → 0");

    r = eval_at("X", -5.0, 0.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, -5.0), "X at x=-5 → -5");

    /* Overrides whatever CalcState_Get()->vars['X'-'A'] holds */
    CalcState_Get()->vars['X' - 'A'] = 99.0;
    r                                = eval_at("X^2-1", 1.0, 0.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "X^2-1 at x=1 → 0 (overrides var)");
    CalcState_Get()->vars['X' - 'A'] = 0.0;
}

/* =========================================================================
 * Group 12 — Error handling
 * ====================================================================== */

/* Invariants:
 *   - 1/0 → CALC_ERR_DIV_ZERO; domain violations (sqrt(-1), ln(-1), asin(2)) → CALC_ERR_DOMAIN.
 *   - Implicit close paren at end of expression: "(2+2" evaluates to 4 (TI-81 behaviour).
 *   - Unbalanced close paren "2+2)" is CALC_ERR_SYNTAX; double operator "2++2" is CALC_ERR_SYNTAX.
 *   - NOT tested: evaluation stack depth exhaustion, overflow to double infinity.           */
static void test_errors(void)
{
    CalcResult_t r;

    r = eval_expr("1/0", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_DIV_ZERO, "1/0 → DIV_ZERO");

    r = eval_expr("\xE2\x88\x9A(" CALC_SYM_NEG "1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_IMAGINARY, "sqrt(-1) → ERROR 03 (imaginary root)");

    r = eval_expr("ln(" CALC_SYM_NEG "1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_DOMAIN, "ln(-1) → DOMAIN");

    r = eval_expr("log(" CALC_SYM_NEG "1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_DOMAIN, "log(-1) → DOMAIN");

    r = eval_expr("asin(2)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_DOMAIN, "asin(2) → DOMAIN");

    r = eval_expr("2++2", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_SYNTAX, "2++2 → SYNTAX");

    r = eval_expr("(2+2", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 4.0, "(2+2 → 4 (implicit close paren)");

    r = eval_expr("2+2)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_SYNTAX, "2+2) → SYNTAX (unbalanced close)");

    r = eval_expr("sin(0", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 0.0, "sin(0 → 0 (implicit close after function)");

    r = eval_expr("\xE2\x88\x9A(4", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 2.0, "√(4 → 2 (implicit close after sqrt)");

    r = eval_expr("abs(" CALC_SYM_NEG "3", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 3.0, "abs(-3 → 3 (implicit close)");

    r = eval_expr("(1+(2+3", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 6.0, "(1+(2+3 → 6 (nested implicit close)");
}

/* =========================================================================
 * Group 13 — Calc_FormatResult
 * ====================================================================== */

/* Invariants:
 *   - Integers format without a decimal point in Float mode; trailing zeros are trimmed.
 *   - Scientific notation (uppercase E) appears when more than 10 digits are needed
 *     before the point, or 0 < |x| < 1e-3 (guidebook p. 1-15).
 *   - Fix N mode shows exactly N decimal places, padding with trailing zeros if needed.
 *   - NOT tested: NaN/Inf formatting, results that overflow the output buffer.            */
static void test_format_result(void)
{
    char buf[32];

    (CalcState_Get()->decimal_mode = (uint8_t)(0)); /* Float mode */

    /* Integers format without decimal point */
    Calc_FormatResult(CalcState_Get(), 3.0, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strcmp(buf, "3") == 0, "3.0 → \"3\"");

    Calc_FormatResult(CalcState_Get(), 0.0, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strcmp(buf, "0") == 0, "0.0 → \"0\"");

    Calc_FormatResult(CalcState_Get(), -7.0, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strcmp(buf, CALC_SYM_NEG "7") == 0, "-7.0 → \"-7\"");

    /* Non-integers: trailing zeros trimmed */
    Calc_FormatResult(CalcState_Get(), 3.5, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strcmp(buf, "3.5") == 0, "3.5 → \"3.5\"");

    /* Ten digits still fit in Normal mode */
    Calc_FormatResult(CalcState_Get(), 1234567890.0, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strcmp(buf, "1234567890") == 0, "1234567890.0 → \"1234567890\"");

    /* Eleven digits → scientific notation (uppercase E) */
    Calc_FormatResult(CalcState_Get(), 12345678901.0, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strcmp(buf, "1.23456789E10") == 0, "12345678901.0 → \"1.23456789E10\"");

    /* Tiny non-zero value → scientific notation */
    Calc_FormatResult(CalcState_Get(), 0.0000001, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strchr(buf, 'E') != NULL, "0.0000001 → scientific notation");

    /* Fix 2 mode: mode=3 → fix_decimals=2 */
    CalcState_Get()->decimal_mode = 3;
    Calc_FormatResult(CalcState_Get(), 3.14159, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strcmp(buf, "3.14") == 0, "3.14159 in Fix2 → \"3.14\"");

    Calc_FormatResult(CalcState_Get(), 3.0, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strcmp(buf, "3.00") == 0, "3.0 in Fix2 → \"3.00\"");

    (CalcState_Get()->decimal_mode = (uint8_t)(0)); /* reset to Float */
}

/* =========================================================================
 * Group 14 — Matrix operations
 * Setup: [A]=[[1,2],[3,4]]  [B]=[[5,6],[7,8]]
 * ====================================================================== */

/* Invariants:
 *   - det, T (transpose), +, * require dimension compatibility; mismatch → CALC_ERR_MATRIX_OP (ERROR 05).
 *   - Matrix operation results are placed in the scratch slot (CalcState_Get()->matrices[3]).
 *   - NOT tested: matrix division, matrix inversion.                                       */
static void test_matrix_ops(void)
{
    CalcResult_t r;

    /* Configure 2×2 matrices */
    CalcState_Get()->matrices[0].rows       = 2;
    CalcState_Get()->matrices[0].cols       = 2;
    CalcState_Get()->matrices[0].data[0][0] = 1.0;
    CalcState_Get()->matrices[0].data[0][1] = 2.0;
    CalcState_Get()->matrices[0].data[1][0] = 3.0;
    CalcState_Get()->matrices[0].data[1][1] = 4.0;

    CalcState_Get()->matrices[1].rows       = 2;
    CalcState_Get()->matrices[1].cols       = 2;
    CalcState_Get()->matrices[1].data[0][0] = 5.0;
    CalcState_Get()->matrices[1].data[0][1] = 6.0;
    CalcState_Get()->matrices[1].data[1][0] = 7.0;
    CalcState_Get()->matrices[1].data[1][1] = 8.0;

    /* det([A]) = 1*4 - 2*3 = -2 */
    r = eval_expr("det([A])", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && !r.has_matrix && NEAR(r.value, -2.0), "det([A])=-2");

    /* det([B]) = 5*8 - 6*7 = -2 */
    r = eval_expr("det([B])", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && !r.has_matrix && NEAR(r.value, -2.0), "det([B])=-2");

    /* [A]+[B] → [[6,8],[10,12]] stored in CalcState_Get()->matrices[3] */
    r = eval_expr("[A]+[B]", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.has_matrix, "[A]+[B] → matrix result");
    if (r.has_matrix && r.matrix_idx < CALC_MATRIX_COUNT) {
        CalcMatrix_t *m = &CalcState_Get()->matrices[r.matrix_idx];
        TEST_ASSERT_TRUE_MESSAGE(NEAR(m->data[0][0], 6.0) && NEAR(m->data[0][1], 8.0) &&
                                     NEAR(m->data[1][0], 10.0) && NEAR(m->data[1][1], 12.0),
                                 "[A]+[B] values: [[6,8],[10,12]]");
    } else {
        TEST_FAIL_MESSAGE("[A]+[B] produced invalid matrix_idx");
    }

    /* [A]*[B] → [[19,22],[43,50]] */
    r = eval_expr("[A]*[B]", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.has_matrix, "[A]*[B] → matrix result");
    if (r.has_matrix && r.matrix_idx < CALC_MATRIX_COUNT) {
        CalcMatrix_t *m = &CalcState_Get()->matrices[r.matrix_idx];
        TEST_ASSERT_TRUE_MESSAGE(NEAR(m->data[0][0], 19.0) && NEAR(m->data[0][1], 22.0) &&
                                     NEAR(m->data[1][0], 43.0) && NEAR(m->data[1][1], 50.0),
                                 "[A]*[B] values: [[19,22],[43,50]]");
    } else {
        TEST_FAIL_MESSAGE("[A]*[B] produced invalid matrix_idx");
    }

    /* Transpose of [A]: [[1,3],[2,4]] */
    r = eval_expr("[A]T", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.has_matrix, "[A]T → matrix result");
    if (r.has_matrix && r.matrix_idx < CALC_MATRIX_COUNT) {
        CalcMatrix_t *m = &CalcState_Get()->matrices[r.matrix_idx];
        TEST_ASSERT_TRUE_MESSAGE(NEAR(m->data[0][0], 1.0) && NEAR(m->data[0][1], 3.0) &&
                                     NEAR(m->data[1][0], 2.0) && NEAR(m->data[1][1], 4.0),
                                 "[A]T values: [[1,3],[2,4]]");
    } else {
        TEST_FAIL_MESSAGE("[A]T produced invalid matrix_idx");
    }
}

/* Programs saved before 2026-12-06 spell the row operations and Round( in
 * lower case: those lines still run (CONTRIBUTING "Breaking changes"). */
static void test_old_lower_case_names(void)
{
    CalcMatrix_t *a = &CalcState_Get()->matrices[0];
    a->rows = a->cols = 2;
    a->data[0][0] = 1.0, a->data[0][1] = 2.0, a->data[1][0] = 3.0, a->data[1][1] = 4.0;
    static const char *const lines[] = {"rowSwap([A],1,2)", "row+([A],1,2)", "*row(2,[A],1)",
                                        "*row+(2,[A],1,2)"};
    for (size_t i = 0; i < sizeof lines / sizeof lines[0]; i++) {
        CalcResult_t r = eval_expr(lines[i], 0, false, false);
        TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.has_matrix, lines[i]);
    }
    CalcResult_t r = eval_expr("round(3.7,0)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 4.0, "round(3.7,0)");
}

/* =========================================================================
 * Group 15 — Matrix row operations
 * Setup: [A]=[[1,2],[3,4]] (2×2)
 * ====================================================================== */

/* Invariants:
 *   - RowSwap, Row+, *Row, *Row+ are non-destructive on the source; result goes to scratch slot.
 *   - Row indices are 1-based (TI-81 convention); row 0 or row > rows → CALC_ERR_DOMAIN.
 *   - NOT tested: column operations, row ops on rectangular (non-square) matrices.        */
static void test_matrix_row_ops(void)
{
    CalcResult_t r;

    CalcState_Get()->matrices[0].rows       = 2;
    CalcState_Get()->matrices[0].cols       = 2;
    CalcState_Get()->matrices[0].data[0][0] = 1.0;
    CalcState_Get()->matrices[0].data[0][1] = 2.0;
    CalcState_Get()->matrices[0].data[1][0] = 3.0;
    CalcState_Get()->matrices[0].data[1][1] = 4.0;

    /* RowSwap([A],1,2) → rows 1 and 2 swapped → [[3,4],[1,2]] */
    r = eval_expr("RowSwap([A],1,2)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.has_matrix, "RowSwap([A],1,2) → matrix");
    if (r.has_matrix && r.matrix_idx < CALC_MATRIX_COUNT) {
        CalcMatrix_t *m = &CalcState_Get()->matrices[r.matrix_idx];
        TEST_ASSERT_TRUE_MESSAGE(NEAR(m->data[0][0], 3.0) && NEAR(m->data[0][1], 4.0) &&
                                     NEAR(m->data[1][0], 1.0) && NEAR(m->data[1][1], 2.0),
                                 "rowSwap values: [[3,4],[1,2]]");
    } else {
        TEST_FAIL_MESSAGE("rowSwap invalid result");
    }

    /* Row+([A],1,2) → row2 += row1, stored in row 2 (p. 6-9) → [[1,2],[4,6]] */
    r = eval_expr("Row+([A],1,2)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.has_matrix, "Row+([A],1,2) → matrix");
    if (r.has_matrix && r.matrix_idx < CALC_MATRIX_COUNT) {
        CalcMatrix_t *m = &CalcState_Get()->matrices[r.matrix_idx];
        TEST_ASSERT_TRUE_MESSAGE(NEAR(m->data[0][0], 1.0) && NEAR(m->data[0][1], 2.0) &&
                                     NEAR(m->data[1][0], 4.0) && NEAR(m->data[1][1], 6.0),
                                 "row+ values: [[1,2],[4,6]]");
    } else {
        TEST_FAIL_MESSAGE("row+ invalid result");
    }

    /* *Row(2,[A],1) → row1 *= 2 → [[2,4],[3,4]] */
    r = eval_expr("*Row(2,[A],1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.has_matrix, "*Row(2,[A],1) → matrix");
    if (r.has_matrix && r.matrix_idx < CALC_MATRIX_COUNT) {
        CalcMatrix_t *m = &CalcState_Get()->matrices[r.matrix_idx];
        TEST_ASSERT_TRUE_MESSAGE(NEAR(m->data[0][0], 2.0) && NEAR(m->data[0][1], 4.0) &&
                                     NEAR(m->data[1][0], 3.0) && NEAR(m->data[1][1], 4.0),
                                 "*row values: [[2,4],[3,4]]");
    } else {
        TEST_FAIL_MESSAGE("*row invalid result");
    }

    /* *Row+(2,[A],1,2) → row2 += 2*row1 (p. 6-9) → [[1,2],[3+2, 4+4]] = [[1,2],[5,8]] */
    r = eval_expr("*Row+(2,[A],1,2)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.has_matrix, "*Row+(2,[A],1,2) → matrix");
    if (r.has_matrix && r.matrix_idx < CALC_MATRIX_COUNT) {
        CalcMatrix_t *m = &CalcState_Get()->matrices[r.matrix_idx];
        TEST_ASSERT_TRUE_MESSAGE(NEAR(m->data[0][0], 1.0) && NEAR(m->data[0][1], 2.0) &&
                                     NEAR(m->data[1][0], 5.0) && NEAR(m->data[1][1], 8.0),
                                 "*row+ values: [[1,2],[5,8]]");
    } else {
        TEST_FAIL_MESSAGE("*row+ invalid result");
    }

    /* Out-of-range row index → CALC_ERR_DOMAIN */
    r = eval_expr("RowSwap([A],1,5)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_DOMAIN, "rowSwap out-of-range row → DOMAIN");

    r = eval_expr("Row+([A],1,5)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_DOMAIN, "row+ out-of-range row → DOMAIN");
}

/* =========================================================================
 * Group 16 — Matrix subtraction and scalar scaling
 * Setup: [A]=[[1,2],[3,4]]  [B]=[[5,6],[7,8]]  [C]=3×3 (default)
 * ====================================================================== */

/* Invariants:
 *   - Dimension mismatch between matrices is CALC_ERR_MATRIX_OP (not silent truncation).
 *   - Scalar-matrix multiplication is commutative: 2*[A] and [A]*2 give the same result.
 *   - NOT tested: matrix-matrix division (undefined on TI-81).                            */
static void test_matrix_sub_scale(void)
{
    CalcResult_t r;

    CalcState_Get()->matrices[0].rows       = 2;
    CalcState_Get()->matrices[0].cols       = 2;
    CalcState_Get()->matrices[0].data[0][0] = 1.0;
    CalcState_Get()->matrices[0].data[0][1] = 2.0;
    CalcState_Get()->matrices[0].data[1][0] = 3.0;
    CalcState_Get()->matrices[0].data[1][1] = 4.0;

    CalcState_Get()->matrices[1].rows       = 2;
    CalcState_Get()->matrices[1].cols       = 2;
    CalcState_Get()->matrices[1].data[0][0] = 5.0;
    CalcState_Get()->matrices[1].data[0][1] = 6.0;
    CalcState_Get()->matrices[1].data[1][0] = 7.0;
    CalcState_Get()->matrices[1].data[1][1] = 8.0;

    /* [A]-[B] → [[-4,-4],[-4,-4]] */
    r = eval_expr("[A]-[B]", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.has_matrix, "[A]-[B] → matrix");
    if (r.has_matrix && r.matrix_idx < CALC_MATRIX_COUNT) {
        CalcMatrix_t *m = &CalcState_Get()->matrices[r.matrix_idx];
        TEST_ASSERT_TRUE_MESSAGE(NEAR(m->data[0][0], -4.0) && NEAR(m->data[0][1], -4.0) &&
                                     NEAR(m->data[1][0], -4.0) && NEAR(m->data[1][1], -4.0),
                                 "[A]-[B] values: [[-4,-4],[-4,-4]]");
    } else {
        TEST_FAIL_MESSAGE("[A]-[B] invalid result");
    }

    /* 2*[A] → [[2,4],[6,8]] */
    r = eval_expr("2*[A]", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.has_matrix, "2*[A] → matrix");
    if (r.has_matrix && r.matrix_idx < CALC_MATRIX_COUNT) {
        CalcMatrix_t *m = &CalcState_Get()->matrices[r.matrix_idx];
        TEST_ASSERT_TRUE_MESSAGE(NEAR(m->data[0][0], 2.0) && NEAR(m->data[0][1], 4.0) &&
                                     NEAR(m->data[1][0], 6.0) && NEAR(m->data[1][1], 8.0),
                                 "2*[A] values: [[2,4],[6,8]]");
    } else {
        TEST_FAIL_MESSAGE("2*[A] invalid result");
    }

    /* [A]*3 → [[3,6],[9,12]] */
    r = eval_expr("[A]*3", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.has_matrix, "[A]*3 → matrix");
    if (r.has_matrix && r.matrix_idx < CALC_MATRIX_COUNT) {
        CalcMatrix_t *m = &CalcState_Get()->matrices[r.matrix_idx];
        TEST_ASSERT_TRUE_MESSAGE(NEAR(m->data[0][0], 3.0) && NEAR(m->data[0][1], 6.0) &&
                                     NEAR(m->data[1][0], 9.0) && NEAR(m->data[1][1], 12.0),
                                 "[A]*3 values: [[3,6],[9,12]]");
    } else {
        TEST_FAIL_MESSAGE("[A]*3 invalid result");
    }

    /* Dimension mismatch: [A] is 2×2, [C] is 3×3 → ERROR 05 (p. 6-7) */
    r = eval_expr("[A]+[C]", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_MATRIX_OP, "[A]+[C] dimension mismatch → MATRIX_OP");
}

/* =========================================================================
 * Group 17 — ANS as matrix reference (CalcState_Get()->ans_is_matrix=true)
 * ====================================================================== */

/* Invariants:
 *   - When CalcState_Get()->ans_is_matrix=true, ANS in an expression refers to CalcState_Get()->matrices[3] (scratch slot).
 *   - Matrix ANS participates in the same operations as named matrices ([A], [B], etc.).
 *   - NOT tested: ANS as a matrix inside a program (executor path).                       */
static void test_ans_matrix(void)
{
    CalcResult_t r;

    /* Set up [A] = [[1,2],[3,4]] and ANS slot = 2×2 identity */
    CalcState_Get()->matrices[0].rows       = 2;
    CalcState_Get()->matrices[0].cols       = 2;
    CalcState_Get()->matrices[0].data[0][0] = 1.0;
    CalcState_Get()->matrices[0].data[0][1] = 2.0;
    CalcState_Get()->matrices[0].data[1][0] = 3.0;
    CalcState_Get()->matrices[0].data[1][1] = 4.0;

    CalcState_Get()->matrices[3].rows       = 2;
    CalcState_Get()->matrices[3].cols       = 2;
    CalcState_Get()->matrices[3].data[0][0] = 1.0;
    CalcState_Get()->matrices[3].data[0][1] = 0.0;
    CalcState_Get()->matrices[3].data[1][0] = 0.0;
    CalcState_Get()->matrices[3].data[1][1] = 1.0;

    /* det(ANS) — ANS = 2×2 identity, det = 1 */
    r = eval_expr("det(Ans)", 3.0, true, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && !r.has_matrix && NEAR(r.value, 1.0),
                             "det(Ans) with ans_is_matrix=true → 1");

    /* ANS+[A] — identity + [[1,2],[3,4]] = [[2,2],[3,5]] */
    /* Reset ANS slot to identity before this test */
    CalcState_Get()->matrices[3].data[0][0] = 1.0;
    CalcState_Get()->matrices[3].data[0][1] = 0.0;
    CalcState_Get()->matrices[3].data[1][0] = 0.0;
    CalcState_Get()->matrices[3].data[1][1] = 1.0;

    r = eval_expr("Ans+[A]", 3.0, true, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.has_matrix, "Ans+[A] → matrix result");
    if (r.has_matrix && r.matrix_idx < CALC_MATRIX_COUNT) {
        CalcMatrix_t *m = &CalcState_Get()->matrices[r.matrix_idx];
        TEST_ASSERT_TRUE_MESSAGE(NEAR(m->data[0][0], 2.0) && NEAR(m->data[0][1], 2.0) &&
                                     NEAR(m->data[1][0], 3.0) && NEAR(m->data[1][1], 5.0),
                                 "Ans+[A] values: [[2,2],[3,5]]");
    } else {
        TEST_FAIL_MESSAGE("Ans+[A] invalid result");
    }

    /* [A]T via ANS — transpose the identity */
    CalcState_Get()->matrices[3].data[0][0] = 1.0;
    CalcState_Get()->matrices[3].data[0][1] = 0.0;
    CalcState_Get()->matrices[3].data[1][0] = 0.0;
    CalcState_Get()->matrices[3].data[1][1] = 1.0;

    r = eval_expr("AnsT", 3.0, true, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.has_matrix, "AnsT (transpose of Ans) → matrix");
}

/* =========================================================================
 * Group 18 — Round([M], n): element-wise matrix rounding
 * Setup: [A]=[[1.4, 2.6],[3.14, 0.05]]
 * ====================================================================== */

/* Invariants:
 *   - Round([M], n) applies element-wise to every cell; result placed in scratch slot.
 *   - NOT tested: Round([M], n) with n < 0 or n > 9, or a non-square matrix.             */
static void test_matrix_round(void)
{
    CalcResult_t r;

    CalcState_Get()->matrices[0].rows       = 2;
    CalcState_Get()->matrices[0].cols       = 2;
    CalcState_Get()->matrices[0].data[0][0] = 1.4;
    CalcState_Get()->matrices[0].data[0][1] = 2.6;
    CalcState_Get()->matrices[0].data[1][0] = 3.14;
    CalcState_Get()->matrices[0].data[1][1] = 0.05;

    /* Round([A],0) → [[1,3],[3,0]] */
    r = eval_expr("Round([A],0)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.has_matrix, "Round([A],0) → matrix");
    if (r.has_matrix && r.matrix_idx < CALC_MATRIX_COUNT) {
        CalcMatrix_t *m = &CalcState_Get()->matrices[r.matrix_idx];
        TEST_ASSERT_TRUE_MESSAGE(NEAR(m->data[0][0], 1.0) && NEAR(m->data[0][1], 3.0) &&
                                     NEAR(m->data[1][0], 3.0) && NEAR(m->data[1][1], 0.0),
                                 "Round([A],0) values: [[1,3],[3,0]]");
    } else {
        TEST_FAIL_MESSAGE("Round([A],0) invalid result");
    }

    /* Round([A],1) → [[1.4,2.6],[3.1,0.1]] */
    r = eval_expr("Round([A],1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.has_matrix, "Round([A],1) → matrix");
    if (r.has_matrix && r.matrix_idx < CALC_MATRIX_COUNT) {
        CalcMatrix_t *m = &CalcState_Get()->matrices[r.matrix_idx];
        TEST_ASSERT_TRUE_MESSAGE(NEAR(m->data[0][0], 1.4) && NEAR(m->data[0][1], 2.6) &&
                                     NEAR(m->data[1][0], 3.1) && NEAR(m->data[1][1], 0.1),
                                 "Round([A],1) values: [[1.4,2.6],[3.1,0.1]]");
    } else {
        TEST_FAIL_MESSAGE("Round([A],1) invalid result");
    }
}

/* =========================================================================
 * Group 19 — Boundary and edge cases
 * ====================================================================== */

/* Invariants:
 *   - 0! = 1 (by definition); n! for n < 0 → CALC_ERR_DOMAIN.
 *   - det of a non-square matrix → CALC_ERR_MATRIX_OP; det of a 1×1 matrix = the element.
 *   - nCr: r == n is valid (returns 1); r == n+1 → CALC_ERR_DOMAIN (boundary).
  *   - n! range and overflow are tested in the precision group.                           */
static void test_boundary(void)
{
    CalcResult_t r;

    /* det of non-square matrix → CALC_ERR_MATRIX_OP */
    CalcState_Get()->matrices[0].rows       = 1;
    CalcState_Get()->matrices[0].cols       = 2;
    CalcState_Get()->matrices[0].data[0][0] = 1.0;
    CalcState_Get()->matrices[0].data[0][1] = 2.0;
    r                                       = eval_expr("det([A])", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_MATRIX_OP, "det(non-square) → MATRIX_OP");

    /* Factorial: 0! = 1 */
    r = eval_expr("0!", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 1.0, "0! = 1");

    /* Factorial: 5! = 120 */
    r = eval_expr("5!", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 120.0, "5! = 120");

    /* Factorial of negative (via parenthesis) → DOMAIN */
    r = eval_expr("(" CALC_SYM_NEG "1)!", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_DOMAIN, "(-1)! → DOMAIN");

    /* Factorial: 10! = 3628800 */
    r = eval_expr("10!", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 3628800.0), "10! = 3628800");

    /* mat_mul dimension mismatch: [A](1×2) * [B](2×2) is OK; [B](2×2) * [A](1×2) fails */
    CalcState_Get()->matrices[1].rows       = 2;
    CalcState_Get()->matrices[1].cols       = 2;
    CalcState_Get()->matrices[1].data[0][0] = 1.0;
    CalcState_Get()->matrices[1].data[1][1] = 1.0;
    r                                       = eval_expr("[B]*[A]", 0, false, false); /* 2×2 * 1×2: cols(B)=2 != rows(A)=1 */
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_MATRIX_OP, "[B](2×2)*[A](1×2) dimension mismatch → MATRIX_OP");

    /* nCr with r > n (boundary: exactly r==n is valid, r==n+1 is not) */
    r = eval_expr("3 nCr 3", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 1.0, "3 nCr 3 = 1 (boundary)");

    r = eval_expr("3 nCr 4", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_DOMAIN, "3 nCr 4 → DOMAIN (r > n)");

    /* Singleton matrix: det([[k]]) = k */
    CalcState_Get()->matrices[0].rows       = 1;
    CalcState_Get()->matrices[0].cols       = 1;
    CalcState_Get()->matrices[0].data[0][0] = 7.0;
    r                                       = eval_expr("det([A])", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 7.0), "det([[7]]) = 7");

    /* Singular matrix: det = 0 */
    CalcState_Get()->matrices[0].rows       = 2;
    CalcState_Get()->matrices[0].cols       = 2;
    CalcState_Get()->matrices[0].data[0][0] = 1.0;
    CalcState_Get()->matrices[0].data[0][1] = 2.0;
    CalcState_Get()->matrices[0].data[1][0] = 2.0;
    CalcState_Get()->matrices[0].data[1][1] = 4.0;
    r                                       = eval_expr("det([A])", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "det(singular) = 0");
}

/* =========================================================================
 * Group 20 — Tokenizer coverage: pi constant, e constant,
 *            implicit multiplication, T-after-paren
 * ====================================================================== */

/* Invariants:
 *   - Both ASCII "pi" keyword and UTF-8 π (U+03C0) evaluate to the same constant.
 *   - "e" as a standalone token is Euler's number, not a variable.
 *   - Implicit multiplication is recognised: number-before-paren (2(3+1)), number-before-function
 *     (2sin(0)), number-before-constant (2pi).
 *   - 'T' (transpose) is recognised after ')' as well as after ']'.
 *   - NOT tested: implicit multiplication after a closing paren ((2)(3)).                 */
static void test_tokenizer_coverage(void)
{
    CalcResult_t r;

    /* pi constant (ASCII "pi" keyword) */
    r = eval_expr("pi/pi", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.0), "pi/pi = 1");

    r = eval_expr("Round(sin(pi),0)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "Round(sin(pi),0) = 0");

    /* e constant (bare Euler's number) */
    r = eval_expr("ln(e)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.0), "ln(e) = 1");

    r = eval_expr("e>2", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 1.0, "e > 2 → 1");

    /* Implicit multiplication: number adjacent to number (2pi) */
    r = eval_expr("2pi", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 6.28318), "2pi = 2*pi");

    /* Implicit multiplication: number adjacent to function (2sin(0)) */
    r = eval_expr("2sin(0)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "2sin(0) = 0");

    /* Implicit multiplication: number adjacent to paren (2(3+1)) */
    r = eval_expr("2(3+1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value == 8.0, "2(3+1) = 8");

    /* UTF-8 π (0xCF 0x80) — separate from ASCII "pi" keyword */
    r = eval_expr("\xcf\x80/\xcf\x80", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.0), "UTF-8 pi/pi = 1");

    /* rand — evaluates at tokenize time to a value in [0, 1) */
    r = eval_expr("rand", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value >= 0.0 && r.value < 1.0,
                             "rand in [0, 1)");

    r = eval_expr("rand*0+5", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 5.0), "rand*0+5 = 5");

    /* 2^-.5 — '-' after '^' before '.' (decimal negative literal) */
    r = eval_expr("4^" CALC_SYM_NEG ".5", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.5), "4^-.5 = 0.5");

    /* Operator between ( and , in a function call — exercises shunting_yard
       COMMA handler loop body (pop operator before pushing output for arg 2) */
    r = eval_expr("Round(3+0.7,0)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 4.0), "Round(3+0.7,0) = 4");

    /* Comma outside a function call → CALC_ERR_SYNTAX */
    r = eval_expr("1,2", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_SYNTAX, "1,2 (comma outside func) → SYNTAX");

    /* T (transpose) immediately after closing paren — ([A])T */
    CalcState_Get()->matrices[0].rows       = 2;
    CalcState_Get()->matrices[0].cols       = 2;
    CalcState_Get()->matrices[0].data[0][0] = 1.0;
    CalcState_Get()->matrices[0].data[0][1] = 2.0;
    CalcState_Get()->matrices[0].data[1][0] = 3.0;
    CalcState_Get()->matrices[0].data[1][1] = 4.0;

    r = eval_expr("([A])T", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.has_matrix, "([A])T → matrix result");
    if (r.has_matrix && r.matrix_idx < CALC_MATRIX_COUNT) {
        CalcMatrix_t *m = &CalcState_Get()->matrices[r.matrix_idx];
        TEST_ASSERT_TRUE_MESSAGE(NEAR(m->data[0][0], 1.0) && NEAR(m->data[0][1], 3.0) &&
                                     NEAR(m->data[1][0], 2.0) && NEAR(m->data[1][1], 4.0),
                                 "([A])T values: [[1,3],[2,4]]");
    } else {
        TEST_FAIL_MESSAGE("([A])T invalid result");
    }
}

/* =========================================================================
 * Group 19 — Property: sin²(x)+cos²(x) = 1 for 1,000 values in [0, 4π)
 * ====================================================================== */

/* Invariants:
 *   - sin²(x)+cos²(x) = 1 holds within 1e-3 for every sample (within 1e-12).
 *   - NOT tested: samples outside [0, 4π), values that require catastrophic cancellation. */
static void test_pythagorean_identity(void)
{
    CalcState_Get()->decimal_mode = 0;
    CalcResult_t r;
    int          failures = 0;
    for (int i = 0; i < 1000; i++) {
        double x = (double)i * 4.0 * 3.14159265358979 / 1000.0;
        char   expr[64];
        snprintf(expr, sizeof(expr), "(sin %.17g)^2+(cos %.17g)^2", x, x);
        r = eval_expr(expr, 0.0, false, false);
        if (r.error != CALC_OK || fabs(r.value - 1.0) >= 1e-12) {
            failures++;
            if (failures <= 3)
                printf("  FAIL at x=%.6g: %s val=%.8g err=%d\n",
                       x, expr, (double)r.value, r.error);
        }
    }
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, failures, "samples violating sin²+cos²=1");
}

/* =========================================================================
 * Group 20 — Property: Calc_FormatResult scientific-notation boundaries
 * Threshold (Normal mode): more than 10 digits before the point, or 0 < |val| < 1e-3
 * All scientific output uses uppercase 'E'.
 * ====================================================================== */

/* Invariants:
 *   - Scientific notation (uppercase E) is used for |x| >= 1e7 or (0 < |x| < 1e-3).
 *   - Values in the normal range must NOT use scientific notation.
 *   - Zero never uses scientific notation.
 *   - 9999999999.5 rounds to 1E10 at 10 digits, so it switches to scientific. */
static void test_format_sci_boundary(void)
{
    char buf[32];
    CalcState_Get()->decimal_mode = 0;

    /* Values in the normal display range — must NOT use scientific notation */
    static const double non_sci[] = {
        9999999999.0, 12345678.0, 1000000.0, 100.0, 1.0, 0.001};
    for (size_t i = 0; i < sizeof(non_sci) / sizeof(non_sci[0]); i++) {
        Calc_FormatResult(CalcState_Get(), non_sci[i], buf, sizeof(buf));
        TEST_ASSERT_TRUE_MESSAGE(strpbrk(buf, "eE") == NULL,
                                 "value in normal range must not use scientific notation");
    }

    /* Values at or above the upper threshold — must use scientific (uppercase E) */
    static const double sci_hi[] = {1e10, 12345678901.0, -1e10, 9999999999.5};
    for (size_t i = 0; i < sizeof(sci_hi) / sizeof(sci_hi[0]); i++) {
        Calc_FormatResult(CalcState_Get(), sci_hi[i], buf, sizeof(buf));
        TEST_ASSERT_TRUE_MESSAGE(strchr(buf, 'E') != NULL,
                                 "value needing > 10 digits must use scientific notation");
    }

    /* Values below the lower threshold (non-zero) — must use scientific (uppercase E) */
    /* 0.0001 is now below the 1e-3 threshold per TI-81 guidebook */
    static const double sci_lo[] = {0.0001, 1e-5, 1e-7, 1e-10, -5e-6};
    for (size_t i = 0; i < sizeof(sci_lo) / sizeof(sci_lo[0]); i++) {
        Calc_FormatResult(CalcState_Get(), sci_lo[i], buf, sizeof(buf));
        TEST_ASSERT_TRUE_MESSAGE(strchr(buf, 'E') != NULL,
                                 "non-zero value with |val| < 1e-3 must use scientific notation");
    }

    /* Zero must never use scientific notation */
    Calc_FormatResult(CalcState_Get(), 0.0, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strpbrk(buf, "eE") == NULL, "0.0 must not use scientific notation");
}

/* =========================================================================
 * Group 21 — Sci and Eng notation modes
 * ====================================================================== */

/* Invariants:
 *   - Sci mode: all non-zero values expressed as mantissa × 10^n; zero stays "0".
 *   - Eng mode: exponent is always a multiple of 3; mantissa is in [1, 1000).
 *   - Fix N interacts with Sci/Eng: mantissa is formatted to exactly N decimal places.
 *   - NOT tested: Sci and Eng simultaneously active (only one notation mode at a time). */
static void test_notation_modes(void)
{
    char buf[32];

    /* --- Sci mode, Float decimals ---------------------------------------- */
    CalcState_Get()->notation     = 1;
    CalcState_Get()->decimal_mode = 0;

    /* Zero always displays as "0" */
    Calc_FormatResult(CalcState_Get(), 0.0, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strcmp(buf, "0") == 0, "Sci: 0 → \"0\"");

    /* 1000 → mantissa 1.0, all trailing zeros trimmed → "1E3" */
    Calc_FormatResult(CalcState_Get(), 1000.0, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strcmp(buf, "1E3") == 0, "Sci: 1000 → \"1E3\"");

    /* 0.001 → mantissa 1.0, exponent -3 → "1E-3" */
    Calc_FormatResult(CalcState_Get(), 0.001, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strcmp(buf, "1E" CALC_SYM_NEG "3") == 0, "Sci: 0.001 → \"1E-3\"");

    /* Negative value */
    Calc_FormatResult(CalcState_Get(), -1000.0, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strcmp(buf, CALC_SYM_NEG "1E3") == 0, "Sci: -1000 → \"-1E3\"");

    /* Value with significant decimal digits — check uppercase E present */
    Calc_FormatResult(CalcState_Get(), 12345.678, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strchr(buf, 'E') != NULL && strchr(buf, 'e') == NULL,
                             "Sci: 12345.678 uses uppercase E");
    /* Exponent must be 4 */
    TEST_ASSERT_TRUE_MESSAGE(strstr(buf, "E4") != NULL, "Sci: 12345.678 exponent is 4");

    /* --- Sci mode, Fix 2 decimals --------------------------------------- */
    (CalcState_Get()->decimal_mode = (uint8_t)(3)); /* mode 3 → Fix 2 */

    /* 1000 in Fix2: "1.00E3" */
    Calc_FormatResult(CalcState_Get(), 1000.0, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strcmp(buf, "1.00E3") == 0, "Sci Fix2: 1000 → \"1.00E3\"");

    /* 12345 in Fix2 */
    Calc_FormatResult(CalcState_Get(), 12345.0, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strstr(buf, "E4") != NULL, "Sci Fix2: 12345 exponent is 4");

    CalcState_Get()->decimal_mode = 0;

    /* --- Eng mode, Float decimals --------------------------------------- */
    CalcState_Get()->notation = 2;

    /* Zero */
    Calc_FormatResult(CalcState_Get(), 0.0, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strcmp(buf, "0") == 0, "Eng: 0 → \"0\"");

    /* 1000: exp10=3, mod3=0, eng_exp=3, mantissa=1 → "1E3" */
    Calc_FormatResult(CalcState_Get(), 1000.0, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strcmp(buf, "1E3") == 0, "Eng: 1000 → \"1E3\"");

    /* 1000000: eng_exp=6, mantissa=1 → "1E6" */
    Calc_FormatResult(CalcState_Get(), 1000000.0, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strcmp(buf, "1E6") == 0, "Eng: 1000000 → \"1E6\"");

    /* 12000: eng_exp=3, mantissa=12 → "12E3" */
    Calc_FormatResult(CalcState_Get(), 12000.0, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strcmp(buf, "12E3") == 0, "Eng: 12000 → \"12E3\"");

    /* 120000: eng_exp=3, mantissa=120 → "120E3" */
    Calc_FormatResult(CalcState_Get(), 120000.0, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strcmp(buf, "120E3") == 0, "Eng: 120000 → \"120E3\"");

    /* 0.001: exp10=-3, mod3=0, eng_exp=-3, mantissa=1 → "1E-3" */
    Calc_FormatResult(CalcState_Get(), 0.001, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strcmp(buf, "1E" CALC_SYM_NEG "3") == 0, "Eng: 0.001 → \"1E-3\"");

    /* 0.000001: exp10=-6, mod3=0, eng_exp=-6, mantissa=1 → "1E-6" */
    Calc_FormatResult(CalcState_Get(), 0.000001, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strcmp(buf, "1E" CALC_SYM_NEG "6") == 0, "Eng: 0.000001 → \"1E-6\"");

    /* Exponent is always a multiple of 3 */
    static const double eng_vals[] = {
        1.0, 10.0, 100.0, 1e4, 1e5, 0.01, 0.0001};
    for (size_t i = 0; i < sizeof(eng_vals) / sizeof(eng_vals[0]); i++) {
        Calc_FormatResult(CalcState_Get(), eng_vals[i], buf, sizeof(buf));
        char *ep = strchr(buf, 'E');
        TEST_ASSERT_TRUE_MESSAGE(ep != NULL, "Eng: output contains 'E'");
        if (ep != NULL) {
            int exp_val = atoi(ep + 1);
            TEST_ASSERT_TRUE_MESSAGE(exp_val % 3 == 0, "Eng: exponent is a multiple of 3");
        }
    }

    /* --- Eng mode, Fix 2 decimals --------------------------------------- */
    (CalcState_Get()->decimal_mode = (uint8_t)(3)); /* Fix 2 */

    /* 12000 in Fix2: mantissa=12.0, dec=2 → "12.00E3" */
    Calc_FormatResult(CalcState_Get(), 12000.0, buf, sizeof(buf));
    TEST_ASSERT_TRUE_MESSAGE(strcmp(buf, "12.00E3") == 0, "Eng Fix2: 12000 → \"12.00E3\"");

    CalcState_Get()->decimal_mode = 0;
    (CalcState_Get()->notation = (uint8_t)(0)); /* restore Normal */
}

/* =========================================================================
 * Group 5c — nDeriv( numerical derivative
 * ====================================================================== */

/* Invariants:
 *   - Uses central-difference (f(x+ε)-f(x-ε))/(2ε) with a fixed ε.
 *   - Float32 catastrophic cancellation limits accuracy to ~5e-4 for polynomials; NEAR_D used.
 *   - d/dX of a linear function is exact; d/dX of sin at x=0 has no cancellation (NEAR used).
 *   - NOT tested: nDeriv of discontinuous functions, nDeriv with variable other than X.   */

/* Float32 catastrophic cancellation in (f(x+ε)-f(x-ε)) limits accuracy to
 * ~5e-4 for polynomial expressions at values around 2–5.  Use a wider
 * tolerance here while keeping standard NEAR for transcendental functions
 * (where cancellation is negligible near zero). */
#define NEAR_D(a, b) (fabs((double)(a) - (double)(b)) < 5e-4)

/* nDeriv('s first argument is copied into a CALC_EXPR_MAX_LEN buffer: one
 * character short of it parses, a full one is ERROR 06, never an overrun. */
static void test_nderiv_long_argument(void)
{
    char arg[CALC_EXPR_MAX_LEN + 1], text[CALC_EXPR_MAX_LEN + 16];
    arg[0] = 'X';
    for (int i = 1; i < CALC_EXPR_MAX_LEN; i++)
        arg[i] = (i % 2) ? '+' : '0';
    arg[CALC_EXPR_MAX_LEN - 1] = '\0';   /* 63 characters: X+0+0…+0 */
    snprintf(text, sizeof text, "nDeriv(%s,X,1)", arg);
    CalcResult_t r = eval_expr(text, 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR_D(r.value, 1.0), "63 characters: d/dX of X is 1");

    arg[CALC_EXPR_MAX_LEN - 1] = '0';
    arg[CALC_EXPR_MAX_LEN]     = '\0';   /* 64 characters: …+00 */
    snprintf(text, sizeof text, "nDeriv(%s,X,1)", arg);
    r = eval_expr(text, 0, false, false);
    TEST_ASSERT_EQUAL_INT_MESSAGE(CALC_ERR_SYNTAX, r.error, "64 characters: too long");
}

/* NDeriv( takes two tokens of the CALC_MAX_TOKENS in its line (the function
 * and its '('; the expression is compiled on its own) and ΔX a third. After
 * 61 tokens it fits exactly: ⁻1+1+…+1+ is 61, NDeriv(X,1 three more. After
 * 62 it is ERROR 07, never a token past the end. */
static void test_nderiv_at_the_token_limit(void)
{
    char text[160] = CALC_SYM_NEG;
    for (int i = 0; i < 30; i++)
        strcat(text, "1+");               /* ⁻ and 60 more: 61 tokens */
    strcat(text, "NDeriv(X,1");
    CalcResult_t r = eval_expr(text, 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR_D(r.value, 29.0),
                             "64 tokens: -1+29 ones+d/dX of X is 29");

    strcpy(text, "1+");
    for (int i = 0; i < 30; i++)
        strcat(text, "1+");               /* 62 tokens */
    strcat(text, "NDeriv(X,1");
    r = eval_expr(text, 0, false, false);
    TEST_ASSERT_EQUAL_INT_MESSAGE(CALC_ERR_OVERFLOW, r.error, "65 tokens: ERROR 07");
}

static void test_nderiv(void)
{
    CalcResult_t r;

    /* d/dX [X^2] at X=3 = 2*3 = 6 */
    r = eval_expr("nDeriv(X^2,X,3)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR_D(r.value, 6.0), "nDeriv(X^2,X,3)=6");

    /* d/dX [X^3] at X=2 = 3*4 = 12 */
    r = eval_expr("nDeriv(X^3,X,2)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR_D(r.value, 12.0), "nDeriv(X^3,X,2)=12");

    /* d/dX [2*X+1] = 2 (constant derivative, exact in binary floating point) */
    r = eval_expr("nDeriv(2*X+1,X,5)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR_D(r.value, 2.0), "nDeriv(2*X+1,X,5)=2");

    /* d/dX [sin(X)] at X=0 = cos(0) = 1 (radians; no cancellation near 0) */
    r = eval_expr("nDeriv(sin(X),X,0)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.0), "nDeriv(sin(X),X,0)=1");

    /* d/dX [X^2] at X=0 = 0 (exact: symmetric about zero) */
    r = eval_expr("nDeriv(X^2,X,0)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "nDeriv(X^2,X,0)=0");

    /* val can be a compound expression: nDeriv(X^2,X,1+1) = 4 */
    r = eval_expr("nDeriv(X^2,X,1+1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR_D(r.value, 4.0), "nDeriv(X^2,X,1+1)=4");

    /* 4-arg form: nDeriv(X^2, X, 3, 0.001) — user-supplied ΔX=0.001; d/dX[X²] at 3 = 6 */
    r = eval_expr("nDeriv(X^2,X,3,0.001)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR_D(r.value, 6.0), "nDeriv(X^2,X,3,0.001)=6");

    /* 4-arg form: user-supplied ΔX=0.01 (larger eps, less cancellation) */
    r = eval_expr("nDeriv(X^2,X,3,0.01)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR_D(r.value, 6.0), "nDeriv(X^2,X,3,0.01)=6");

    /* 4-arg form: ΔX=0 falls back to default 1e-3 (no divide-by-zero) */
    r = eval_expr("nDeriv(X^2,X,3,0)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR_D(r.value, 6.0), "nDeriv(X^2,X,3,0) fallback=6");
}

/* NDeriv(expr,ΔX), the guidebook's (p. 2-4): at the current X. Two
 * arguments only; ΔX 0 divides by zero. */
static void test_nderiv_guidebook_form(void)
{
    CalcResult_t r = eval_at("NDeriv(X^2,.001)", 3.0, 0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR_D(r.value, 6.0), "NDeriv(X^2,.001) at 3");
    r = eval_at("2NDeriv(sin X,.001)+1", 0.0, 0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR_D(r.value, 3.0), "inside an expression");
    TEST_ASSERT_EQUAL_INT(CALC_ERR_DIV_ZERO, eval_at("NDeriv(X^2,0)", 3.0, 0, false).error);
    TEST_ASSERT_EQUAL_INT(CALC_ERR_SYNTAX, eval_at("NDeriv(X^2,X,3)", 3.0, 0, false).error);
}

#undef NEAR_D

/* The NUM and PRB names as the guidebook spells them (p. 2-6, 2-8), and
 * the lower-case ones of programs saved before 2026-12-07. Round( with one
 * argument rounds to ten significant digits. */
static void test_num_names_and_round(void)
{
    static const struct {
        const char *expr;
        double      value;
    } cases[] = {
        {"IPart " CALC_SYM_NEG "2.5", -2.0},
        {"iPart " CALC_SYM_NEG "2.5", -2.0},
        {"FPart " CALC_SYM_NEG "2.5", -0.5},
        {"fPart " CALC_SYM_NEG "2.5", -0.5},
        {"Int " CALC_SYM_NEG "2.5", -3.0},
        {"int " CALC_SYM_NEG "2.5", -3.0},
        {"Round(2.25,1)", 2.3},
        {"Round(1/3)", 0.3333333333},
        {"Round(123456.7890123)", 123456.789},
        {"Round(0)", 0.0},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        CalcResult_t r = eval_expr(cases[i].expr, 0, false, false);
        TEST_ASSERT_EQUAL_INT_MESSAGE(CALC_OK, r.error, cases[i].expr);
        TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-12, cases[i].value, r.value, cases[i].expr);
    }
    static const char *const rands[] = {"Rand", "rand"};
    for (int i = 0; i < 2; i++) {
        CalcResult_t r = eval_expr(rands[i], 0, false, false);
        TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.value > 0.0 && r.value < 1.0, rands[i]);
    }
}

/* =========================================================================
 * Group 5e — Shade( expression pre-compilation (PrepareGraphEquation)
 *
 * Validates the expression evaluation half of the Shade( upgrade:
 * both boundary functions are compiled once then evaluated per-column.
 * Uses the guidebook p. 5-10 example: lower=X+1, upper=X^3-8*X.
 * ====================================================================== */

/* Invariants:
 *   - Calc_PrepareGraphEquation compiles once; Calc_EvalGraphEquation evaluates per column.
 *   - Tests both a shaded region (upper > lower) and an unshaded region (lower > upper).
 *   - An invalid expression that fails PrepareGraphEquation must not crash on eval.
 *   - NOT tested: overlapping boundaries (equal values), non-X variable in Shade expression. */
static void test_shade_expressions(void)
{
    ParsedExpr_t eq_lo, eq_hi;
    CalcResult_t r;

    /* Both expressions compile without error */
    TEST_ASSERT_TRUE_MESSAGE(parse_graph("X+1", 0.0, &eq_lo) == CALC_OK,
                             "Shade lower 'X+1' compiles OK");
    TEST_ASSERT_TRUE_MESSAGE(parse_graph("X^3-8*X", 0.0, &eq_hi) == CALC_OK,
                             "Shade upper 'X^3-8*X' compiles OK");

    /* At X=0: lo=1, hi=0  → lower > upper (no shading here) */
    r = eval_graph(&eq_lo, 0.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.0), "lower X+1 at x=0 → 1");
    r = eval_graph(&eq_hi, 0.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "upper X^3-8X at x=0 → 0");

    /* At X=3: lo=4, hi=27-24=3 → lower > upper (no shading) */
    r = eval_graph(&eq_lo, 3.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 4.0), "lower X+1 at x=3 → 4");
    r = eval_graph(&eq_hi, 3.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 3.0), "upper X^3-8X at x=3 → 3");

    /* At X=-3: lo=-2, hi=-27+24=-3 → lower > upper (no shading) */
    r = eval_graph(&eq_lo, -3.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, -2.0), "lower X+1 at x=-3 → -2");
    r = eval_graph(&eq_hi, -3.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, -3.0), "upper X^3-8X at x=-3 → -3");

    /* At X=4: lo=5, hi=64-32=32 → lower < upper (shaded) */
    r = eval_graph(&eq_lo, 4.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 5.0), "lower X+1 at x=4 → 5");
    r = eval_graph(&eq_hi, 4.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 32.0), "upper X^3-8X at x=4 → 32");
    TEST_ASSERT_TRUE_MESSAGE(r.value > eval_graph(&eq_lo, 4.0, false).value,
                             "upper > lower at x=4 (shaded region)");

    /* At X=-4: lo=-3, hi=-64+32=-32 → lower > upper (no shading) */
    r = eval_graph(&eq_hi, -4.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, -32.0), "upper X^3-8X at x=-4 → -32");

    /* Constant expressions compile and evaluate correctly */
    ParsedExpr_t eq_const;
    TEST_ASSERT_TRUE_MESSAGE(parse_graph("3", 0.0, &eq_const) == CALC_OK,
                             "Shade constant '3' compiles OK");
    r = eval_graph(&eq_const, 99.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 3.0),
                             "constant '3' evaluates to 3 regardless of X");

    /* Invalid expression: the parse fails, and evaluating it anyway is an
     * error, not a crash */
    ParsedExpr_t eq_bad;
    TEST_ASSERT_EQUAL_INT(CALC_ERR_SYNTAX, parse_graph("++", 0.0, &eq_bad));
    r = eval_graph(&eq_bad, 0.0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error != CALC_OK, "invalid Shade expression '++' evaluates to error");
}

/* =========================================================================
 * Group 5d — {x}(n) / {y}(n) stat list element access
 * ====================================================================== */

/* Invariants:
 *   - {x}(n) and {y}(n) use 1-based indices (TI-81 convention); index 0 → CALC_ERR_DOMAIN.
 *   - Index > list_length → CALC_ERR_DOMAIN; index == list_length is valid.
 *   - Unregistered accessors (NULL pointers) return CALC_ERR_DOMAIN on any access.
 *   - NOT tested: negative index, accessor that returns NaN or Inf.                       */

static double s_tx[] = {1.0, 3.0, 5.0, 7.0, 9.0};
static double s_ty[] = {2.0, 4.0, 6.0, 8.0, 10.0};
static int    s_tlen = 5;

static double test_stat_get_x(int n) { return s_tx[n - 1]; }
static double test_stat_get_y(int n) { return s_ty[n - 1]; }
static int    test_stat_get_len(void) { return s_tlen; }

static void test_list_access(void)
{
    CalcResult_t r;

    /* Valid index — basic reads */
    CalcState_Get()->stat_x = test_stat_get_x, CalcState_Get()->stat_y = test_stat_get_y, CalcState_Get()->stat_len = test_stat_get_len;

    r = eval_expr("{x}(1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.0), "{x}(1)=1");

    r = eval_expr("{x}(3)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 5.0), "{x}(3)=5");

    r = eval_expr("{x}(5)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 9.0), "{x}(5)=9");

    r = eval_expr("{y}(2)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 4.0), "{y}(2)=4");

    r = eval_expr("{y}(5)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 10.0), "{y}(5)=10");

    /* Compound expressions */
    r = eval_expr("{x}(1)+{y}(1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 3.0), "{x}(1)+{y}(1)=3");

    r = eval_expr("2*{x}(3)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 10.0), "2*{x}(3)=10");

    /* Out-of-range — index 0 (below 1-based range) */
    r = eval_expr("{x}(0)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_DOMAIN, "{x}(0) → DOMAIN error");

    /* Out-of-range — index beyond list length */
    r = eval_expr("{x}(6)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_DOMAIN, "{x}(6) beyond list → DOMAIN error");

    r = eval_expr("{y}(0)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_DOMAIN, "{y}(0) → DOMAIN error");

    r = eval_expr("{y}(6)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_DOMAIN, "{y}(6) beyond list → DOMAIN error");

    /* Unregistered accessors — DOMAIN error */
    CalcState_Get()->stat_x = NULL, CalcState_Get()->stat_y = NULL, CalcState_Get()->stat_len = NULL;
    r = eval_expr("{x}(1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_DOMAIN, "{x}(1) unregistered → DOMAIN error");

    r = eval_expr("{y}(1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_DOMAIN, "{y}(1) unregistered → DOMAIN error");
}

/* Each statistics variable has the value i + 1; r has none. */
static bool test_stat_var(CalcStatVar_t v, double *out)
{
    if (v == CALC_STAT_R) return false;
    *out = (double)v + 1.0;
    return true;
}

static CalcResult_t eval_name(const char *before, CalcStatVar_t v, const char *after)
{
    char text[64];
    snprintf(text, sizeof text, "%s%s%s", before, Calc_StatVarName(v), after);
    return eval_expr(text, 0, false, false);
}

/* A statistics variable is read when the line runs, by its own symbol
 * (p. 7-11); one not calculated is ERROR 08. */
static void test_stat_variables(void)
{
    CalcState_Get()->stat_var = test_stat_var;
    for (int i = 0; i < CALC_STAT_VAR_COUNT; i++) {
        CalcResult_t r = eval_name("", (CalcStatVar_t)i, "");
        if (i == CALC_STAT_R) {
            TEST_ASSERT_EQUAL_INT_MESSAGE(CALC_ERR_UNDEFINED, r.error, "r not calculated");
            continue;
        }
        TEST_ASSERT_EQUAL_INT_MESSAGE(CALC_OK, r.error, Calc_StatVarName((CalcStatVar_t)i));
        TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-12, i + 1.0, r.value, Calc_StatVarName((CalcStatVar_t)i));
    }
    /* Σx then x² is (Σx)², not Σx² */
    CalcResult_t r = eval_name("", CALC_STAT_SUM_X, CALC_SYM_SQUARE);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 64.0, r.value);
    r = eval_name("2", CALC_STAT_A, "+1");                   /* 2a+1 = 2*13+1 */
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 27.0, r.value);
    r = eval_name("", CALC_STAT_B, "sin 0");                 /* b sin 0, not abs */
    TEST_ASSERT_EQUAL_INT(CALC_OK, r.error);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 0.0, r.value);
    CalcState_Get()->vars['S' - 'A'] = 3.0;
    r                                = eval_expr("SX", 2.0, false, false);                  /* typed S, X: S*X */
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 3.0 * CalcState_Get()->vars['X' - 'A'], r.value);

    CalcState_Get()->stat_var = NULL;
    r                         = eval_name("1+", CALC_STAT_N, "");
    TEST_ASSERT_EQUAL_INT(CALC_ERR_UNDEFINED, r.error);
}

/* Dim{x} is 4 and each RANGE variable its index; with sys_get NULL they
 * are ERROR 08. */
static bool test_sys_get(CalcSysVar_t v, double *out)
{
    *out = (v == CALC_DIM_X) ? 4.0 : (double)v;
    return true;
}

/* The VARS DIM and RNG names are read when the line runs (p. 6-11, 3-17).
 * A name is one symbol, before the letters it starts with: Arow is not A
 * then the old row+(, Tmin is not the parametric T. */
static void test_dim_and_range_variables(void)
{
    CalcContext_t *ctx    = CalcState_Get();
    ctx->matrices[1].rows = 2;
    ctx->matrices[1].cols = 5;
    CalcResult_t r        = eval_expr("Brow*10+Bcol", 0, false, false);
    TEST_ASSERT_EQUAL_INT(CALC_OK, r.error);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 25.0, r.value);
    ctx->vars['A' - 'A'] = 7.0;
    r                    = eval_expr("Arow+(1)", 0, false, false);   /* Arow + 1, [A] 3x3 */
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 4.0, r.value);

    r = eval_expr("Xmin", 0, false, false);
    TEST_ASSERT_EQUAL_INT(CALC_ERR_UNDEFINED, r.error);
    ctx->sys_get = test_sys_get;
    r            = eval_expr("Dim{x}+Tstep", 0, false, false);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 4.0 + CALC_RNG_TSTEP, r.value);
    ParsedExpr_t p;
    TEST_ASSERT_EQUAL_INT(CALC_OK, parse_expr("Tmin+T", 0, false, true, &p));   /* parametric */
    r = eval_parsed(&p, 0.0, 100.0, false);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, CALC_RNG_TMIN + 100.0, r.value);
    r = eval_expr("2Xres", 0, false, false);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 2.0 * CALC_RNG_XRES, r.value);
    ctx->sys_get = NULL;
}

/* =========================================================================
 * Group [5f] — ° and r angle-override postfix operators (guidebook p. 2-3/2-5)
 * ====================================================================== */

/* Invariants:
 *   - '°' postfix converts argument to radians regardless of current angle mode.
 *   - 'r' postfix forces radians regardless of current angle mode.
 *   - Each operator is a no-op when the active mode already matches the override.
 *   - NOT tested: postfix applied to compound sub-expressions, postfix chaining (e.g. 45°r). */
static void test_angle_postfix(void)
{
    CalcResult_t r;

    /* Guidebook example: sin 45° in RAD mode → sin(π/4) ≈ 0.7071 */
    r = eval_expr("sin(45\xC2\xB0)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.70710678), "sin(45deg) in RAD mode ≈ 0.7071");

    /* Same expression in DEG mode — ° is a no-op; still sin(45°) ≈ 0.7071 */
    r = eval_expr("sin(45\xC2\xB0)", 0, false, true);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.70710678), "sin(45deg) in DEG mode ≈ 0.7071");

    /* Guidebook example: sin 2r in DEG mode → sin(2 radians) ≈ 0.9093 */
    r = eval_expr("sin(2r)", 0, false, true);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.90929743), "sin(2r) in DEG mode ≈ 0.9093");

    /* Same expression in RAD mode — r is a no-op; still sin(2) ≈ 0.9093 */
    r = eval_expr("sin(2r)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.90929743), "sin(2r) in RAD mode ≈ 0.9093");

    /* cos(180°) must equal -1 regardless of angle mode */
    r = eval_expr("cos(180\xC2\xB0)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, -1.0), "cos(180deg) in RAD mode = -1");
    r = eval_expr("cos(180\xC2\xB0)", 0, false, true);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, -1.0), "cos(180deg) in DEG mode = -1");

    /* cos(pi r) = cos(π radians) = -1 regardless of mode */
    r = eval_expr("cos(3.14159265r)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, -1.0), "cos(pi r) in RAD mode = -1");
    r = eval_expr("cos(3.14159265r)", 0, false, true);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, -1.0), "cos(pi r) in DEG mode = -1");

    /* Non-trig use: 90° as a standalone value in RAD mode → π/2 */
    r = eval_expr("90\xC2\xB0", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 3.14159265 / 2.0), "90deg standalone in RAD = pi/2");

    /* Non-trig use: 90° as a standalone value in DEG mode → 90 (no-op) */
    r = eval_expr("90\xC2\xB0", 0, false, true);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 90.0), "90deg standalone in DEG = 90");

    /* Arithmetic: 90° + 90° in RAD mode → π/2 + π/2 = π */
    r = eval_expr("90\xC2\xB0+90\xC2\xB0", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 3.14159265), "90deg+90deg in RAD = pi");
}

/* =========================================================================
 * Group 22 — Matrix inversion, squaring, and negation (Bug 8)
 * Setup: [A]=[[1,2],[3,4]] (2×2, det=-2, invertible)
 *        [C]=[[1,0],[0,1]] (2×2 identity, for ^2 verification)
 * ====================================================================== */

/* Invariants:
 *   - [A]^-1 produces A^-1 such that [A]*[A]^-1 ≈ identity.
 *   - [A]^2 is equivalent to [A]*[A].
 *   - -[A] negates all elements element-wise.
 *   - Inverting a singular matrix returns CALC_ERR_MATRIX_OP (p. 6-7).
 *   - [A]^3 and other unsupported exponents return CALC_ERR_DOMAIN.
 *   - Only a square matrix inverts (p. A-5: "square matrix (det ≠ 0)"): a 2×3 one
 *     is CALC_ERR_MATRIX_OP, from the expression and from CalcMatrix_Invert itself.
 *   - NOT tested: inversion of 1×1 matrix.      */
static void test_matrix_invert_sq_neg(void)
{
    CalcResult_t r;

    CalcState_Get()->matrices[0].rows       = 2;
    CalcState_Get()->matrices[0].cols       = 2;
    CalcState_Get()->matrices[0].data[0][0] = 1.0;
    CalcState_Get()->matrices[0].data[0][1] = 2.0;
    CalcState_Get()->matrices[0].data[1][0] = 3.0;
    CalcState_Get()->matrices[0].data[1][1] = 4.0;

    /* [A]^-1 → [[-2, 1],[1.5, -0.5]] (inverse of [[1,2],[3,4]]) */
    r = eval_expr("[A]" CALC_SYM_INV, 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.has_matrix, "[A]^-1 → matrix result");
    if (r.has_matrix && r.matrix_idx < CALC_MATRIX_COUNT) {
        CalcMatrix_t *m = &CalcState_Get()->matrices[r.matrix_idx];
        TEST_ASSERT_TRUE_MESSAGE(NEAR(m->data[0][0], -2.0) && NEAR(m->data[0][1], 1.0) &&
                                     NEAR(m->data[1][0], 1.5) && NEAR(m->data[1][1], -0.5),
                                 "[A]^-1 values: [[-2,1],[1.5,-0.5]]");
    } else {
        TEST_FAIL_MESSAGE("[A]^-1 invalid matrix_idx");
    }

    /* [A]^2 → [A]*[A] = [[7,10],[15,22]] */
    r = eval_expr("[A]" CALC_SYM_SQUARE, 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.has_matrix, "[A]^2 → matrix result");
    if (r.has_matrix && r.matrix_idx < CALC_MATRIX_COUNT) {
        CalcMatrix_t *m = &CalcState_Get()->matrices[r.matrix_idx];
        TEST_ASSERT_TRUE_MESSAGE(NEAR(m->data[0][0], 7.0) && NEAR(m->data[0][1], 10.0) &&
                                     NEAR(m->data[1][0], 15.0) && NEAR(m->data[1][1], 22.0),
                                 "[A]^2 values: [[7,10],[15,22]]");
    } else {
        TEST_FAIL_MESSAGE("[A]^2 invalid matrix_idx");
    }

    /* -[A] → [[-1,-2],[-3,-4]] */
    r = eval_expr(CALC_SYM_NEG "[A]", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && r.has_matrix, "-[A] → matrix result");
    if (r.has_matrix && r.matrix_idx < CALC_MATRIX_COUNT) {
        CalcMatrix_t *m = &CalcState_Get()->matrices[r.matrix_idx];
        TEST_ASSERT_TRUE_MESSAGE(NEAR(m->data[0][0], -1.0) && NEAR(m->data[0][1], -2.0) &&
                                     NEAR(m->data[1][0], -3.0) && NEAR(m->data[1][1], -4.0),
                                 "-[A] values: [[-1,-2],[-3,-4]]");
    } else {
        TEST_FAIL_MESSAGE("-[A] invalid matrix_idx");
    }

    /* Singular matrix ^-1 → CALC_ERR_MATRIX_OP */
    CalcState_Get()->matrices[1].rows       = 2;
    CalcState_Get()->matrices[1].cols       = 2;
    CalcState_Get()->matrices[1].data[0][0] = 1.0;
    CalcState_Get()->matrices[1].data[0][1] = 2.0;
    CalcState_Get()->matrices[1].data[1][0] = 2.0;
    CalcState_Get()->matrices[1].data[1][1] = 4.0;
    r                                       = eval_expr("[B]^" CALC_SYM_NEG "1", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_MATRIX_OP, "singular [B]^-1 → MATRIX_OP");

    /* Non-square [B] (2×3) ^-1 → CALC_ERR_MATRIX_OP */
    CalcState_Get()->matrices[1].cols = 3;
    r                                 = eval_expr("[B]^" CALC_SYM_NEG "1", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_MATRIX_OP, "non-square [B]^-1 → MATRIX_OP");
    CalcMatrix_t inv;
    TEST_ASSERT_FALSE_MESSAGE(CalcMatrix_Invert(&CalcState_Get()->matrices[1], &inv),
                              "CalcMatrix_Invert refuses a non-square matrix");

    /* Unsupported exponent [A]^3 → CALC_ERR_DOMAIN */
    r = eval_expr("[A]^3", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_DOMAIN, "[A]^3 (unsupported) → DOMAIN");
}

/* =========================================================================
 * Group 23 — Matrix element read [A](r,c) as expression operand (Bug 9)
 * Setup: [A]=[[10,20],[30,40]] (2×2)
 * ====================================================================== */

/* Invariants:
 *   - [A](r,c) returns the scalar at (row r, col c) using 1-based indices.
 *   - [A](r,c) can appear in compound expressions ([A](1,1)+[A](2,2)=50).
 *   - Out-of-bounds index (row or col > matrix dim) → CALC_ERR_INVALID.
 *   - NOT tested: [A](0,1) (zero row index), decimal index (behaviour undefined). */
static void test_matrix_element_read(void)
{
    CalcResult_t r;

    CalcState_Get()->matrices[0].rows       = 2;
    CalcState_Get()->matrices[0].cols       = 2;
    CalcState_Get()->matrices[0].data[0][0] = 10.0;
    CalcState_Get()->matrices[0].data[0][1] = 20.0;
    CalcState_Get()->matrices[0].data[1][0] = 30.0;
    CalcState_Get()->matrices[0].data[1][1] = 40.0;

    r = eval_expr("[A](1,1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 10.0), "[A](1,1) = 10");

    r = eval_expr("[A](1,2)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 20.0), "[A](1,2) = 20");

    r = eval_expr("[A](2,1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 30.0), "[A](2,1) = 30");

    r = eval_expr("[A](2,2)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 40.0), "[A](2,2) = 40");

    /* Compound expression: [A](1,1)+[A](2,2) = 10+40 = 50 */
    r = eval_expr("[A](1,1)+[A](2,2)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 50.0), "[A](1,1)+[A](2,2) = 50");

    /* Out-of-bounds: row 3 in a 2×2 matrix → CALC_ERR_INVALID */
    r = eval_expr("[A](3,1)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_INVALID, "[A](3,1) out-of-bounds → INVALID");

    /* Out-of-bounds: col 3 in a 2×2 matrix → CALC_ERR_INVALID */
    r = eval_expr("[A](1,3)", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_INVALID, "[A](1,3) out-of-bounds → INVALID");

    /* No element access pattern: [A] alone still produces a whole-matrix ref */
    r = eval_expr("det([A])", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, -200.0), "det([A]) = -200 (10*40-20*30)");
}

/* =========================================================================
 * main
 * ====================================================================== */
/* =========================================================================
 * Group — Precision, range and display (guidebook p. 1-15, B-3)
 * ====================================================================== */

/* Invariants:
 *   - Results carry at least 10 significant digits and display rounded to 10.
 *   - |result| >= 1E100 anywhere in the evaluation is ERROR 01 (never "inf").
 *   - Fractions display without a leading zero, as the guidebook prints them.
 *   - Expected strings marked "guidebook" are copied from its worked examples. */
static void test_precision_and_range(void)
{
    static const struct {
        const char *expr;
        const char *shown;
    } cases[] = {
        {"123456789+1", "123456790"},
        {"2/3", ".6666666667"},
        {CALC_SYM_NEG "1/4", CALC_SYM_NEG ".25"},
        {"1/3*3", "1"},
        {".1+.2", ".3"},
        {"2^.5", "1.414213562"},
        {"10^50", "1E50"},
        {"10^99*9", "9E99"},
        {"10^" CALC_SYM_NEG "99/10", "0"},   /* underflow to 0 */
        {"sinh .5", ".5210953055"},   /* guidebook */
        {"cosh .5", "1.127625965"},   /* guidebook */
        {"tanh .5", ".4621171573"},   /* guidebook */
        {"Round(" CALC_SYM_NEG "23.45,1)", CALC_SYM_NEG "23.5"},   /* guidebook */
        {"69!", "1.711224524E98"},
    };
    char buf[32];
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        CalcResult_t r = eval_expr(cases[i].expr, 0, false, false);
        Calc_FormatResult(CalcState_Get(), r.value, buf, sizeof(buf));
        bool ok = (r.error == CALC_OK) && strcmp(buf, cases[i].shown) == 0;
        if (!ok) printf("    %s: error %d, shown \"%s\", want \"%s\"\n",
                        cases[i].expr, r.error, buf, cases[i].shown);
        TEST_ASSERT_TRUE_MESSAGE(ok, cases[i].expr);
    }

    static const char *overflow[] = {"10^100", "10^50*10^50", "10^20*10^20*10^20*10^20*10^20", "70!"};
    for (size_t i = 0; i < sizeof(overflow) / sizeof(overflow[0]); i++) {
        CalcResult_t r = eval_expr(overflow[i], 0, false, false);
        if (r.error != CALC_ERR_RESULT_OVERFLOW)
            printf("    %s: error %d, want ERROR 01\n", overflow[i], r.error);
        TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_RESULT_OVERFLOW, overflow[i]);
    }

    /* Arguments that once hung the evaluator or hit undefined behaviour */
    static const struct {
        const char *expr;
        CalcError_t want;
    } hazards[] = {
        {"(10^9)!", CALC_ERR_RESULT_OVERFLOW},  /* was a 1E9-step loop */
        {"(10^9) nCr (5*10^8)", CALC_ERR_RESULT_OVERFLOW},  /* stops once past 1E100 */
        {"(10^9) nPr (10^9)", CALC_ERR_RESULT_OVERFLOW},
        {"2.5!", CALC_ERR_DOMAIN},           /* integers only (p. B-17) */
        {CALC_SYM_NEG "3!", CALC_OK},                   /* -(3!) */
        {".1+.2=.3", CALC_OK},
        {"(" CALC_SYM_NEG "3)!", CALC_ERR_DOMAIN},
        {"5 nCr 2.5", CALC_ERR_DOMAIN},
        {"RowSwap([A],10^50,1)", CALC_ERR_DOMAIN},           /* huge index: no UB cast */
        {"\xE2\x88\x9A" CALC_SYM_NEG "4", CALC_ERR_IMAGINARY},        /* ERROR 03: root with imaginary result */
        {"(" CALC_SYM_NEG "8)^.5", CALC_ERR_IMAGINARY},
        {"0^" CALC_SYM_NEG "1", CALC_ERR_DIV_ZERO},
        {CALC_SYM_CBRT "(" CALC_SYM_NEG "8)", CALC_OK},              /* real cube root of a negative */
    };
    for (size_t i = 0; i < sizeof(hazards) / sizeof(hazards[0]); i++) {
        CalcResult_t h = eval_expr(hazards[i].expr, 0, false, false);
        if (h.error != hazards[i].want)
            printf("    %s: error %d, want %d\n", hazards[i].expr, h.error, hazards[i].want);
        TEST_ASSERT_TRUE_MESSAGE(h.error == hazards[i].want, hazards[i].expr);
    }

    /* Trig is exact at multiples of 90° (guidebook p. 2-2: sin π = 0) */
    TEST_ASSERT_EQUAL_DOUBLE(0.0, eval_expr("sin \xCF\x80", 0, false, false).value);
    TEST_ASSERT_EQUAL_DOUBLE(0.0, eval_expr("cos 90", 0, false, true).value);
    TEST_ASSERT_EQUAL_DOUBLE(-1.0, eval_expr("sin 270", 0, false, true).value);
    TEST_ASSERT_EQUAL_DOUBLE(0.0, eval_expr("tan 180", 0, false, true).value);
    TEST_ASSERT_EQUAL_INT(CALC_ERR_DOMAIN, eval_expr("tan 90", 0, false, true).error);
    TEST_ASSERT_EQUAL_INT(CALC_ERR_DOMAIN, eval_expr("tan(\xCF\x80/2)", 0, false, false).error);

    /* Order of evaluation (guidebook p. 1-8): ^ before prefix functions,
     * implied multiplication before a number binds tighter than a function */
    static const struct {
        const char *expr;
        double      value;
    } eos[] = {
        {"sin 2^2", -0.7568024953079282},   /* sin(4) */
        {"sin (2)^2", -0.7568024953079282},   /* parentheses only group */
        {"(sin 2)^2", 0.8268218104318059},
        {CALC_SYM_NEG "2^2", -4.0},
        {"\xE2\x88\x9A"
         "4^2",
         4.0},              /* √(4²) */
        {"sin 2\xCF\x80", 0.0},                   /* sin(2π) */
        {"3log 100", 6.0},                   /* 3·log 100 */
        {"6/2(1+2)", 1.0},                   /* implied × before ÷ */
        {"6/2*(1+2)", 9.0},
        {"abs " CALC_SYM_NEG "1.2+1", 2.2},
        {"sin cos 0", 0.8414709848078965},    /* right to left */
        {"2^3!", 64.0},                   /* ! before ^ */
        {"5 nCr 2*2", 20.0},                   /* nCr before * */
        {CALC_SYM_CBRT "(125", 5.0},          /* guidebook p. 2-4 */
        {CALC_SYM_CBRT "(" CALC_SYM_NEG "8)", -2.0},
    };
    for (size_t i = 0; i < sizeof(eos) / sizeof(eos[0]); i++) {
        CalcResult_t e = eval_expr(eos[i].expr, 0, false, false);
        TEST_ASSERT_EQUAL_INT_MESSAGE(CALC_OK, e.error, eos[i].expr);
        TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, eos[i].value, e.value, eos[i].expr);
    }

    /* Comparisons use the TI-81's 13 stored digits */
    TEST_ASSERT_TRUE_MESSAGE(eval_expr(".1+.2=.3", 0, false, false).value == 1.0, ".1+.2=.3 is true");
    TEST_ASSERT_TRUE_MESSAGE(eval_expr("1/3=.3333333333333", 0, false, false).value == 1.0, "1/3 equals its 13-digit form");
    TEST_ASSERT_TRUE_MESSAGE(eval_expr("1/3=.333333333333", 0, false, false).value == 0.0, "but not a 12-digit form");

    /* An intermediate overflow is an error even if the final value would fit */
    CalcResult_t r = eval_expr("10^60*10^60/10^60", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_RESULT_OVERFLOW, "intermediate 1E120 → ERROR 01");
}

/* The symbols keys type as a group (calc_engine.h): x², x³ and x⁻¹ apply
 * before ^ (p. 1-8), EE is part of its number (p. 1-17), and the same
 * characters typed one key at a time mean what those keys mean. */
static void test_key_symbols(void)
{
    CalcState_Get()->vars['A' - 'A'] = 2.0;
    CalcState_Get()->vars['E' - 'A'] = 5.0;
    CalcState_Get()->vars['N' - 'A'] = 3.0;
    CalcState_Get()->vars['S' - 'A'] = 7.0;
    CalcState_Get()->vars['X' - 'A'] = 4.0;
    static const struct {
        const char *expr;
        double      value;
    } k[] = {
        {"2^3" CALC_SYM_SQUARE, 512.0},          /* 2^(3²): x² before ^ */
        {CALC_SYM_NEG "9" CALC_SYM_SQUARE, -81.0},           /* p. 1-9 */
        {"2" CALC_SYM_CUBE, 8.0},
        {"4" CALC_SYM_INV, 0.25},
        {"A" CALC_SYM_SQUARE "N", 12.0},         /* A²·N */
        {CALC_SYM_NEG ".1234" CALC_SYM_EE CALC_SYM_NEG "5", -.1234e-5},  /* p. 1-17 */
        {"1.5" CALC_SYM_EE "3+1", 1501.0},
        {CALC_SYM_EE "2", 100.0},                /* E2 alone is 1E2 */
        {"2" CALC_SYM_EE "2" CALC_SYM_SQUARE, 40000.0},   /* (2E2)² */
        {"2E3", 30.0},                           /* the letter E: 2·E·3 */
        {"2" CALC_SYM_TEN "^3", 2000.0},         /* 2·10^3, not 210^3 */
        {CALC_SYM_TEN "^" CALC_SYM_NEG "2", .01},
        {CALC_SYM_ANS "+1", 43.0},
        {"ANS", 42.0},                           /* A·N·S */
        {"0X", 0.0},                             /* 0·X, not hexadecimal */
        {"2" CALC_SYM_CUBE "\xE2\x88\x9A"
         "4",
         16.0},   /* 2³·√4: a cube, then √ */
        {CALC_SYM_CBRT "8", 2.0},
        {"sinh" CALC_SYM_INV " 0", 0.0},          /* MATH HYP 4 */
        {"cosh" CALC_SYM_INV " 1", 0.0},
        {"tanh" CALC_SYM_INV " 0", 0.0},
    };
    for (size_t i = 0; i < sizeof(k) / sizeof(k[0]); i++) {
        CalcResult_t r = eval_expr(k[i].expr, 42.0, false, false);
        TEST_ASSERT_EQUAL_INT_MESSAGE(CALC_OK, r.error, k[i].expr);
        TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, k[i].value, r.value, k[i].expr);
    }
    /* A number needs its exponent after EE */
    TEST_ASSERT_EQUAL_INT(CALC_ERR_SYNTAX, eval_expr("2" CALC_SYM_EE, 0, false, false).error);
}

void setUp(void)
{
    CalcContext_Init(CalcState_Get());   /* a fresh calculator for every test */
    reset_state();
}

void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_arithmetic);
    RUN_TEST(test_precision_and_range);
    RUN_TEST(test_negation);
    RUN_TEST(test_parentheses);
    RUN_TEST(test_trig_radians);
    RUN_TEST(test_trig_degrees);
    RUN_TEST(test_angle_postfix);
    RUN_TEST(test_hyp_functions);
    RUN_TEST(test_nderiv);
    RUN_TEST(test_nderiv_long_argument);
    RUN_TEST(test_nderiv_at_the_token_limit);
    RUN_TEST(test_nderiv_guidebook_form);
    RUN_TEST(test_num_names_and_round);
    RUN_TEST(test_shade_expressions);
    RUN_TEST(test_list_access);
    RUN_TEST(test_stat_variables);
    RUN_TEST(test_dim_and_range_variables);
    RUN_TEST(test_math_functions);
    RUN_TEST(test_comparison_operators);
    RUN_TEST(test_probability);
    RUN_TEST(test_ans_substitution);
    RUN_TEST(test_variables);
    RUN_TEST(test_evaluate_at);
    RUN_TEST(test_errors);
    RUN_TEST(test_format_result);
    RUN_TEST(test_matrix_ops);
    RUN_TEST(test_matrix_row_ops);
    RUN_TEST(test_old_lower_case_names);
    RUN_TEST(test_matrix_sub_scale);
    RUN_TEST(test_ans_matrix);
    RUN_TEST(test_matrix_round);
    RUN_TEST(test_boundary);
    RUN_TEST(test_tokenizer_coverage);
    RUN_TEST(test_pythagorean_identity);
    RUN_TEST(test_format_sci_boundary);
    RUN_TEST(test_notation_modes);
    RUN_TEST(test_matrix_invert_sq_neg);
    RUN_TEST(test_matrix_element_read);
    RUN_TEST(test_key_symbols);
    return UNITY_END();
}
