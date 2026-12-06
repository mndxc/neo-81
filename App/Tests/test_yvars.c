/**
 * @file    test_yvars.c
 * @brief   Host-compiled tests for Y-VARS calc_engine integration.
 *
 * Covers:
 *   1. Y₁–Y₄ with no registered equations → evaluate to 0
 *   2. Y₁ reference evaluates the registered equation at x_val
 *   3. Y₁ in a composite expression (Y₁+1, 2*Y₁)
 *   4. Y₂–Y₄ with independent equations
 *   5. Reentrancy guard — Y₁ equation that itself references Y₁ returns 0
 *      for the inner reference rather than infinite-looping
 *   6. Y₁ in Calc_EvaluateAt — correct x_val propagated
 *   8. X₁t–Y₃t evaluate the parametric equations at the stored T
 *
 * Build and run (no ARM toolchain required):
 *   cmake -S App/Tests -B build-tests
 *   cmake --build build-tests
 *   ./build-tests/test_yvars
 *
 * Returns 0 on all pass, 1 on any failure.
 */

#include "unity.h"
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "calc_engine.h"
#include "calc_test_ctx.h"

#define NEAR(a, b) (fabs((double)(a) - (double)(b)) < 1e-4)

/* -------------------------------------------------------------------------
 * Test equation storage (simulating graph_state.equations[][64])
 * ---------------------------------------------------------------------- */

#define EQ_SLOTS 4
static char s_eqs[EQ_SLOTS][64];

static void reset_eqs(void)
{
    for (int i = 0; i < EQ_SLOTS; i++)
        s_eqs[i][0] = '\0';
    for (int i = 0; i < 26; i++)
        CalcState_Get()->vars[i] = 0.0;
}

/* =========================================================================
 * Group 1 — No registered equations → Y₁–Y₄ evaluate to 0
 * ====================================================================== */
static void test_unregistered(void)
{
    CalcState_Get()->y_equations = NULL, CalcState_Get()->y_count = (uint8_t)(0);

    CalcResult_t r;

    r = eval_expr("Y\xE2\x82\x81", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "Y1 unregistered = 0");

    r = eval_expr("Y\xE2\x82\x82", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "Y2 unregistered = 0");

    r = eval_expr("Y\xE2\x82\x83", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "Y3 unregistered = 0");

    r = eval_expr("Y\xE2\x82\x84", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "Y4 unregistered = 0");
}

/* =========================================================================
 * Group 2 — Registered constant equations
 * ====================================================================== */
static void test_constant_eq(void)
{
    reset_eqs();
    strncpy(s_eqs[0], "5", 63);
    CalcState_Get()->y_equations = (const char (*)[64])s_eqs, CalcState_Get()->y_count = (uint8_t)(EQ_SLOTS);

    CalcResult_t r;

    r = eval_expr("Y\xE2\x82\x81", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 5.0), "Y1 = 5");

    r = eval_expr("Y\xE2\x82\x81+1", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 6.0), "Y1+1 = 6");

    r = eval_expr("2*Y\xE2\x82\x81", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 10.0), "2*Y1 = 10");
}

/* =========================================================================
 * Group 3 — Y₁=X equation evaluated at stored X value
 * ====================================================================== */
static void test_x_substitution(void)
{
    reset_eqs();
    strncpy(s_eqs[0], "X", 63);
    CalcState_Get()->y_equations = (const char (*)[64])s_eqs, CalcState_Get()->y_count = (uint8_t)(EQ_SLOTS);

    /* Store X=3, then evaluate Y₁ — should give 3 */
    CalcState_Get()->vars['X' - 'A'] = 3.0;
    CalcResult_t r                   = eval_expr("Y\xE2\x82\x81", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 3.0), "Y1=X, X=3 → 3");

    /* Y₁+2 = 5 */
    r = eval_expr("Y\xE2\x82\x81+2", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 5.0), "Y1+2 = 5 when X=3");

    /* Calc_EvaluateAt overrides X: Y₁ at X=7 should give 7 */
    r = eval_at("Y\xE2\x82\x81", 7.0, 0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 7.0), "Y1=X via EvaluateAt(7) → 7");
}

/* =========================================================================
 * Group 4 — Multiple slots (Y₂, Y₃, Y₄ independent)
 * ====================================================================== */
static void test_multiple_slots(void)
{
    reset_eqs();
    strncpy(s_eqs[0], "2", 63);   /* Y1=2 */
    strncpy(s_eqs[1], "3", 63);   /* Y2=3 */
    strncpy(s_eqs[2], "4", 63);   /* Y3=4 */
    strncpy(s_eqs[3], "5", 63);   /* Y4=5 */
    CalcState_Get()->y_equations = (const char (*)[64])s_eqs, CalcState_Get()->y_count = (uint8_t)(EQ_SLOTS);

    CalcResult_t r;

    r = eval_expr("Y\xE2\x82\x81", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 2.0), "Y1=2");

    r = eval_expr("Y\xE2\x82\x82", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 3.0), "Y2=3");

    r = eval_expr("Y\xE2\x82\x83", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 4.0), "Y3=4");

    r = eval_expr("Y\xE2\x82\x84", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 5.0), "Y4=5");

    r = eval_expr("Y\xE2\x82\x81+Y\xE2\x82\x82+Y\xE2\x82\x83+Y\xE2\x82\x84", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 14.0), "Y1+Y2+Y3+Y4 = 14");
}

/* =========================================================================
 * Group 5 — Y₁ empty slot evaluates to 0 without error
 * ====================================================================== */
static void test_empty_slot(void)
{
    reset_eqs();
    strncpy(s_eqs[0], "7", 63);   /* Y1=7 */
    /* s_eqs[1] left empty */
    CalcState_Get()->y_equations = (const char (*)[64])s_eqs, CalcState_Get()->y_count = (uint8_t)(EQ_SLOTS);

    CalcResult_t r;

    r = eval_expr("Y\xE2\x82\x81", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 7.0), "Y1=7 (non-empty)");

    r = eval_expr("Y\xE2\x82\x82", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "Y2=empty → 0");
}

/* =========================================================================
 * Group 6 — Reentrancy guard: Y₁ self-reference returns 0 for inner call
 * ====================================================================== */
static void test_reentrancy_guard(void)
{
    reset_eqs();
    /* Y₁ equation itself references Y₁ — inner call must not loop */
    strncpy(s_eqs[0], "Y\xE2\x82\x81+1", 63);   /* Y1 = Y1 + 1 */
    CalcState_Get()->y_equations = (const char (*)[64])s_eqs, CalcState_Get()->y_count = (uint8_t)(EQ_SLOTS);

    /* Outer Y₁ calls EvaluateAt("Y₁+1", ...). Inner Y₁ hits depth guard,
     * evaluates to 0. So result should be 0+1 = 1. */
    CalcResult_t r = eval_expr("Y\xE2\x82\x81", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.0),
                             "Y1=Y1+1: inner Y1→0, outer→0+1=1");
}

/* =========================================================================
 * Group 7 — Y₁ with non-trivial expression (sin(X))
 * ====================================================================== */
static void test_trig_equation(void)
{
    reset_eqs();
    strncpy(s_eqs[0], "sin(X)", 63);
    CalcState_Get()->y_equations = (const char (*)[64])s_eqs, CalcState_Get()->y_count = (uint8_t)(EQ_SLOTS);

    /* sin(0) = 0 */
    CalcResult_t r = eval_at("Y\xE2\x82\x81", 0.0, 0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "Y1=sin(0)=0");

    /* sin(π/2) = 1 (radians) */
    r = eval_at("Y\xE2\x82\x81", 3.14159265 / 2.0, 0, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 1.0), "Y1=sin(pi/2)=1");
}

/* =========================================================================
 * Group 8 — X₁t-Y₃t on the Home screen: the pair's equation at the stored T
 * ====================================================================== */
static char s_px[3][64], s_py[3][64];

static void test_param_refs(void)
{
    CalcContext_t *ctx = CalcState_Get();
    strcpy(s_px[0], "T");
    strcpy(s_py[0], "T^3-2T+3");   /* p. 9-10 */
    strcpy(s_px[2], "2T");
    s_py[2][0]   = '\0';
    ctx->param_x = (const char (*)[64])s_px, ctx->param_y = (const char (*)[64])s_py;
    ctx->param_count     = 3;
    ctx->vars['T' - 'A'] = 2.0;

    CalcResult_t r = eval_expr("Y\xE2\x82\x81t", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 7.0), "Y1t at T=2 = 7");
    r = eval_expr("X\xE2\x82\x81t+1", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 3.0), "X1t+1 = 3");
    r = eval_expr("2X\xE2\x82\x83t", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 8.0), "2X3t = 8 (implicit multiply)");
    r = eval_expr("Y\xE2\x82\x83t", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 0.0), "empty Y3t = 0");
    /* X is the variable X, not the start of X₁t */
    ctx->vars['X' - 'A'] = 5.0;
    r                    = eval_expr("X+1", 0, false, false);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK && NEAR(r.value, 6.0), "X+1 = 6");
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
    RUN_TEST(test_unregistered);
    RUN_TEST(test_constant_eq);
    RUN_TEST(test_x_substitution);
    RUN_TEST(test_multiple_slots);
    RUN_TEST(test_empty_slot);
    RUN_TEST(test_reentrancy_guard);
    RUN_TEST(test_trig_equation);
    RUN_TEST(test_param_refs);
    return UNITY_END();
}
