/**
 * @file    test_stat.c
 * @brief   Host unit tests for the pure statistical math layer (calc_stat.c).
 *
 * Tests: 1-Var, LinReg (including variable storage and Pearson r), LnReg,
 *        ExpReg, PwrReg (degenerate), SortX, SortY, Clear.
 *
 * Build and run (no ARM toolchain required):
 *   cmake -S App/Tests -B build-tests && cmake --build build-tests
 *   ctest --test-dir build-tests -R stat
 *
 * Returns 0 on all pass, 1 on any failure.
 */

#include "unity.h"
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "calc_stat.h"
#include "calc_engine.h"   /* CalcState_Get()->vars */
#include "calc_test_ctx.h"

/* --- Test infrastructure -------------------------------------------------- */

#define NEAR(a, b)       (fabs((double)(a) - (double)(b)) < 1e-3)
#define NEARF(a, b, tol) (fabs((double)(a) - (double)(b)) < (double)(tol))

/* --- Helpers -------------------------------------------------------------- */

/** Populate d with n sequential x values 1..n, y values given. */
static void fill_xy(StatData_t *d, const double *xs, const double *ys, uint8_t n)
{
    for (uint8_t i = 0; i < n; i++) {
        d->list_x[i] = xs[i];
        d->list_y[i] = ys[i];
    }
    d->list_len = n;
}

/* --- Tests ---------------------------------------------------------------- */

static void test_1var_basic(void)
{
    StatData_t    d = {0};
    StatResults_t r = {0};

    /* y[i] = 1: each point has frequency 1, so results match the unweighted case */
    double xs[5] = {1.0, 2.0, 3.0, 4.0, 5.0};
    double ys[5] = {1.0, 1.0, 1.0, 1.0, 1.0};
    fill_xy(&d, xs, ys, 5);

    TEST_ASSERT_EQUAL_INT(CALC_OK, CalcStat_Compute1Var(&d, &r));

    TEST_ASSERT_TRUE_MESSAGE(r.valid, "1var_basic: valid");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(r.n, 5.0), "1var_basic: n=5");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(r.mean_x, 3.0), "1var_basic: mean=3");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(r.sum_x, 15.0), "1var_basic: sumx=15");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(r.sum_x2, 55.0), "1var_basic: sumx2=55");
    /* Sample stdev: sqrt(10/4) ≈ 1.5811 */
    TEST_ASSERT_TRUE_MESSAGE(NEARF(r.sx, 1.5811, 0.001), "1var_basic: sx≈1.5811");
    /* Pop stdev: sqrt(2) ≈ 1.4142 */
    TEST_ASSERT_TRUE_MESSAGE(NEARF(r.sigma_x, 1.4142, 0.001), "1var_basic: sigma_x≈1.4142");
}

/* Fewer than two points is ERROR 18 (p. B-6), the results untouched. */
static void test_1var_single(void)
{
    StatData_t    d     = {0};
    StatResults_t r     = {0};
    double        xs[1] = {7.0}, ys[1] = {1.0};
    fill_xy(&d, xs, ys, 1);
    TEST_ASSERT_EQUAL_INT(CALC_ERR_STAT, CalcStat_Compute1Var(&d, &r));
    TEST_ASSERT_FALSE(r.valid);
}

static void test_1var_empty(void)
{
    StatData_t    d = {0};
    StatResults_t r = {0};
    TEST_ASSERT_EQUAL_INT(CALC_ERR_STAT, CalcStat_Compute1Var(&d, &r));
    TEST_ASSERT_FALSE(r.valid);
}

/* A frequency (Y) must be a whole number >= 0: ERROR 18 (p. B-6). */
static void test_1var_bad_frequency(void)
{
    StatData_t    d       = {0};
    StatResults_t r       = {0};
    double        xs[2]   = {1.0, 2.0};
    double        half[2] = {1.0, 1.5}, neg[2] = {-1.0, 2.0};
    fill_xy(&d, xs, half, 2);
    TEST_ASSERT_EQUAL_INT(CALC_ERR_STAT, CalcStat_Compute1Var(&d, &r));
    fill_xy(&d, xs, neg, 2);
    TEST_ASSERT_EQUAL_INT(CALC_ERR_STAT, CalcStat_Compute1Var(&d, &r));
}

static void test_1var_freq_weighted(void)
{
    /* Data: x={2, 5}, y={3, 2} means x=2 appears 3 times, x=5 appears 2 times.
     * Equivalent unweighted dataset: {2, 2, 2, 5, 5}
     * n = 5, Σx = 3*2 + 2*5 = 16, mean = 16/5 = 3.2
     * Σx² = 3*4 + 2*25 = 62
     * Var_s = (62 - 16²/5) / (5-1) = (62 - 51.2) / 4 = 10.8/4 = 2.7  → Sx = sqrt(2.7) ≈ 1.6432
     * Var_p = (62 - 51.2) / 5 = 10.8/5 = 2.16                          → σx = sqrt(2.16) ≈ 1.4697
     */
    StatData_t    d     = {0};
    StatResults_t r     = {0};
    double        xs[2] = {2.0, 5.0};
    double        ys[2] = {3.0, 2.0};
    fill_xy(&d, xs, ys, 2);

    TEST_ASSERT_EQUAL_INT(CALC_OK, CalcStat_Compute1Var(&d, &r));

    TEST_ASSERT_TRUE_MESSAGE(r.valid, "1var_freq: valid");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(r.n, 5.0), "1var_freq: n=5");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(r.sum_x, 16.0), "1var_freq: sumx=16");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(r.sum_x2, 62.0), "1var_freq: sumx2=62");
    TEST_ASSERT_TRUE_MESSAGE(NEARF(r.mean_x, 3.2, 0.001), "1var_freq: mean=3.2");
    TEST_ASSERT_TRUE_MESSAGE(NEARF(r.sx, 1.6432, 0.001), "1var_freq: sx≈1.6432");
    TEST_ASSERT_TRUE_MESSAGE(NEARF(r.sigma_x, 1.4697, 0.001), "1var_freq: sigma_x≈1.4697");
}

static void test_1var_zero_freq_skipped(void)
{
    /* x=3 has freq=0 — must be skipped; x=4 has freq=1 — only valid point */
    StatData_t    d     = {0};
    StatResults_t r     = {0};
    double        xs[2] = {3.0, 4.0};
    double        ys[2] = {0.0, 1.0};
    fill_xy(&d, xs, ys, 2);

    TEST_ASSERT_EQUAL_INT(CALC_OK, CalcStat_Compute1Var(&d, &r));

    TEST_ASSERT_TRUE_MESSAGE(r.valid, "1var_zero_freq: valid");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(r.n, 1.0), "1var_zero_freq: n=1 (zero-freq point skipped)");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(r.mean_x, 4.0), "1var_zero_freq: mean=4");
}

static void test_1var_all_zero_freq(void)
{
    /* All frequencies are zero: x̄ is 0/0, ERROR 02 */
    StatData_t    d     = {0};
    StatResults_t r     = {0};
    double        xs[3] = {1.0, 2.0, 3.0};
    double        ys[3] = {0.0, 0.0, 0.0};
    fill_xy(&d, xs, ys, 3);

    TEST_ASSERT_EQUAL_INT(CALC_ERR_DIV_ZERO, CalcStat_Compute1Var(&d, &r));
    TEST_ASSERT_FALSE(r.valid);
}

static void test_linreg_perfect(void)
{
    /* y = 2x + 1: guidebook y = a + bX => a=1 (intercept), b=2 (slope), r=1.0 */
    StatData_t    d     = {0};
    StatResults_t r     = {0};
    double        xs[3] = {1.0, 2.0, 3.0};
    double        ys[3] = {3.0, 5.0, 7.0};
    fill_xy(&d, xs, ys, 3);

    TEST_ASSERT_EQUAL_INT(CALC_OK, CalcStat_ComputeLinReg(&d, &r));
    TEST_ASSERT_TRUE(r.valid);
    TEST_ASSERT_TRUE_MESSAGE(NEAR(r.n, 3.0), "linreg_perfect: n=3, each point once (Y is not a frequency)");
    TEST_ASSERT_TRUE_MESSAGE(NEAR(r.mean_x, 2.0), "linreg_perfect: mean of X");
    TEST_ASSERT_TRUE_MESSAGE(NEARF(r.reg_a, 1.0, 0.001), "linreg_perfect: a=1 (intercept)");
    TEST_ASSERT_TRUE_MESSAGE(NEARF(r.reg_b, 2.0, 0.001), "linreg_perfect: b=2 (slope)");
    TEST_ASSERT_TRUE_MESSAGE(NEARF(r.reg_r, 1.0, 0.001), "linreg_perfect: r=1");
    TEST_ASSERT_TRUE_MESSAGE(r.last_model == 0, "linreg_perfect: last_model=0");
}

/* a and b are the VARS LR variables (p. 7-9): the user's A and B stay. */
static void test_linreg_leaves_a_and_b(void)
{
    StatData_t    d     = {0};
    StatResults_t r     = {0};
    double        xs[3] = {1.0, 2.0, 3.0};
    double        ys[3] = {3.0, 5.0, 7.0};
    fill_xy(&d, xs, ys, 3);

    /* Clear CalcState_Get()->vars before the call */
    for (int i = 0; i < 26; i++)
        CalcState_Get()->vars[i] = 0.0;
    CalcStat_ComputeLinReg(&d, &r);

    TEST_ASSERT_EQUAL_DOUBLE(0.0, CalcState_Get()->vars[0]);
    TEST_ASSERT_EQUAL_DOUBLE(0.0, CalcState_Get()->vars[1]);
}

static void test_linreg_degenerate(void)
{
    /* A vertical line (all X the same) is ERROR 02 (p. B-4), as is a
     * horizontal one (all Y the same). */
    StatData_t    d     = {0};
    StatResults_t r     = {0};
    double        xs[3] = {2.0, 2.0, 2.0};
    double        ys[3] = {1.0, 3.0, 5.0};
    fill_xy(&d, xs, ys, 3);

    TEST_ASSERT_EQUAL_INT(CALC_ERR_DIV_ZERO, CalcStat_ComputeLinReg(&d, &r));
    double ys_flat[3] = {4.0, 4.0, 4.0}, xs_ok[3] = {1.0, 2.0, 3.0};
    fill_xy(&d, xs_ok, ys_flat, 3);
    TEST_ASSERT_EQUAL_INT(CALC_ERR_DIV_ZERO, CalcStat_ComputeLinReg(&d, &r));
    TEST_ASSERT_FALSE(r.valid);
}

static void test_linreg_too_few(void)
{
    StatData_t    d     = {0};
    StatResults_t r     = {0};
    double        xs[1] = {1.0}, ys[1] = {2.0};
    fill_xy(&d, xs, ys, 1);

    TEST_ASSERT_EQUAL_INT(CALC_ERR_STAT, CalcStat_ComputeLinReg(&d, &r));
    TEST_ASSERT_EQUAL_INT(CALC_ERR_STAT, CalcStat_ComputeLnReg(&d, &r));
    TEST_ASSERT_EQUAL_INT(CALC_ERR_STAT, CalcStat_ComputeExpReg(&d, &r));
    TEST_ASSERT_EQUAL_INT(CALC_ERR_STAT, CalcStat_ComputePwrReg(&d, &r));
}

static void test_lnreg(void)
{
    /* y = 1 + 2*ln(x): guidebook y = a + b*ln(X) => a=1 (intercept), b=2 (slope) */
    StatData_t    d     = {0};
    StatResults_t r     = {0};
    double        xs[4] = {1.0, 2.0, 4.0, 8.0};
    double        ln_xs[4];
    for (int i = 0; i < 4; i++)
        ln_xs[i] = log(xs[i]);
    double ys[4];
    for (int i = 0; i < 4; i++)
        ys[i] = 1.0 + 2.0 * ln_xs[i];
    fill_xy(&d, xs, ys, 4);

    TEST_ASSERT_EQUAL_INT(CALC_OK, CalcStat_ComputeLnReg(&d, &r));
    TEST_ASSERT_TRUE_MESSAGE(NEARF(r.reg_a, 1.0, 0.01), "lnreg: a=1 (intercept)");
    TEST_ASSERT_TRUE_MESSAGE(NEARF(r.reg_b, 2.0, 0.01), "lnreg: b=2 (slope)");
    TEST_ASSERT_TRUE_MESSAGE(NEARF(r.reg_r, 1.0, 0.01), "lnreg: r=1");
    TEST_ASSERT_TRUE_MESSAGE(r.last_model == 1, "lnreg: last_model=1");
}

static void test_expreg(void)
{
    /* y = 2 * e^(0.5*x) = 2 * (e^0.5)^x: guidebook y = a*b^X =>
     * a = 2, b = e^0.5 ≈ 1.6487.
     * Linearized: ln(y) = ln(2) + 0.5*x, intercept=ln(2), slope=0.5
     * After fix: reg_a = exp(intercept) = 2, reg_b = exp(slope) = exp(0.5) ≈ 1.6487 */
    StatData_t    d     = {0};
    StatResults_t r     = {0};
    double        xs[4] = {0.0, 1.0, 2.0, 3.0};
    double        ys[4];
    for (int i = 0; i < 4; i++)
        ys[i] = 2.0 * exp(0.5 * xs[i]);
    fill_xy(&d, xs, ys, 4);

    TEST_ASSERT_EQUAL_INT(CALC_OK, CalcStat_ComputeExpReg(&d, &r));
    TEST_ASSERT_TRUE_MESSAGE(NEARF(r.reg_a, 2.0, 0.01), "expreg: a=2");
    TEST_ASSERT_TRUE_MESSAGE(NEARF(r.reg_b, exp(0.5), 0.01), "expreg: b=exp(0.5)≈1.6487");
    TEST_ASSERT_TRUE_MESSAGE(NEARF(r.reg_r, 1.0, 0.01), "expreg: r=1");
    TEST_ASSERT_TRUE_MESSAGE(r.last_model == 2, "expreg: last_model=2");
}

static void test_pwrreg_perfect(void)
{
    /* y = 2*x^3: guidebook y = a*X^b => a=2, b=3, r=1.0 */
    StatData_t    d     = {0};
    StatResults_t r     = {0};
    double        xs[4] = {1.0, 2.0, 3.0, 4.0};
    double        ys[4] = {2.0, 16.0, 54.0, 128.0};
    fill_xy(&d, xs, ys, 4);

    TEST_ASSERT_EQUAL_INT(CALC_OK, CalcStat_ComputePwrReg(&d, &r));
    TEST_ASSERT_TRUE_MESSAGE(NEARF(r.reg_a, 2.0, 0.01), "pwrreg_perfect: a=2");
    TEST_ASSERT_TRUE_MESSAGE(NEARF(r.reg_b, 3.0, 0.01), "pwrreg_perfect: b=3");
    TEST_ASSERT_TRUE_MESSAGE(NEARF(r.reg_r, 1.0, 0.01), "pwrreg_perfect: r=1");
    TEST_ASSERT_TRUE_MESSAGE(r.last_model == 3, "pwrreg_perfect: last_model=3");
}

/* ln of a value <= 0 is ERROR 04, as ln is on the Home screen: LnReg's X,
 * ExpReg's Y, PwrReg's X and Y (p. 7-9). */
static void test_log_models_need_positive_values(void)
{
    StatData_t    d     = {0};
    StatResults_t r     = {0};
    double        xs[3] = {0.0, 1.0, 2.0}, ys[3] = {1.0, 2.0, 3.0};
    fill_xy(&d, xs, ys, 3);
    TEST_ASSERT_EQUAL_INT(CALC_ERR_DOMAIN, CalcStat_ComputeLnReg(&d, &r));
    TEST_ASSERT_EQUAL_INT(CALC_ERR_DOMAIN, CalcStat_ComputePwrReg(&d, &r));
    TEST_ASSERT_EQUAL_INT(CALC_OK, CalcStat_ComputeExpReg(&d, &r));
    double ys_neg[3] = {1.0, -2.0, 3.0}, xs_pos[3] = {1.0, 2.0, 3.0};
    fill_xy(&d, xs_pos, ys_neg, 3);
    TEST_ASSERT_EQUAL_INT(CALC_ERR_DOMAIN, CalcStat_ComputeExpReg(&d, &r));
    TEST_ASSERT_EQUAL_INT(CALC_ERR_DOMAIN, CalcStat_ComputePwrReg(&d, &r));
    TEST_ASSERT_EQUAL_INT(CALC_OK, CalcStat_ComputeLnReg(&d, &r));
}

static void test_sort_x(void)
{
    StatData_t d     = {0};
    double     xs[4] = {3.0, 1.0, 4.0, 2.0};
    double     ys[4] = {30.0, 10.0, 40.0, 20.0};
    fill_xy(&d, xs, ys, 4);

    CalcStat_SortX(&d);

    TEST_ASSERT_TRUE_MESSAGE(d.list_x[0] == 1.0 && d.list_y[0] == 10.0, "sortx: row0 x=1 y=10");
    TEST_ASSERT_TRUE_MESSAGE(d.list_x[1] == 2.0 && d.list_y[1] == 20.0, "sortx: row1 x=2 y=20");
    TEST_ASSERT_TRUE_MESSAGE(d.list_x[2] == 3.0 && d.list_y[2] == 30.0, "sortx: row2 x=3 y=30");
    TEST_ASSERT_TRUE_MESSAGE(d.list_x[3] == 4.0 && d.list_y[3] == 40.0, "sortx: row3 x=4 y=40");
}

static void test_sort_y(void)
{
    StatData_t d     = {0};
    double     xs[4] = {30.0, 10.0, 40.0, 20.0};
    double     ys[4] = {3.0, 1.0, 4.0, 2.0};
    fill_xy(&d, xs, ys, 4);

    CalcStat_SortY(&d);

    TEST_ASSERT_TRUE_MESSAGE(d.list_y[0] == 1.0 && d.list_x[0] == 10.0, "sorty: row0 y=1 x=10");
    TEST_ASSERT_TRUE_MESSAGE(d.list_y[1] == 2.0 && d.list_x[1] == 20.0, "sorty: row1 y=2 x=20");
    TEST_ASSERT_TRUE_MESSAGE(d.list_y[2] == 3.0 && d.list_x[2] == 30.0, "sorty: row2 y=3 x=30");
    TEST_ASSERT_TRUE_MESSAGE(d.list_y[3] == 4.0 && d.list_x[3] == 40.0, "sorty: row3 y=4 x=40");
}

/* A regression stores the Y statistics (p. 7-10): they are the values when
 * it ran, not the list's now. */
static void test_ystat(void)
{
    /* x={1,2,3,4,5}, y={2,4,6,8,10}: Σy 30, Σy² 220, Σxy 110, ȳ 6,
     * Sy √10 ≈ 3.1623 (n-1), σy √8 ≈ 2.8284 (n) */
    StatData_t    d     = {0};
    StatResults_t r     = {0};
    double        xs[5] = {1.0, 2.0, 3.0, 4.0, 5.0};
    double        ys[5] = {2.0, 4.0, 6.0, 8.0, 10.0};
    fill_xy(&d, xs, ys, 5);
    TEST_ASSERT_EQUAL_INT(CALC_OK, CalcStat_ComputeLinReg(&d, &r));
    d.list_y[0] = 100.0;   /* changing the list afterwards changes nothing */

    static const struct {
        CalcStatVar_t v;
        double        want;
    } k[] = {{CALC_STAT_SUM_Y, 30.0}, {CALC_STAT_SUM_Y2, 220.0}, {CALC_STAT_SUM_XY, 110.0}, {CALC_STAT_MEAN_Y, 6.0}, {CALC_STAT_SY, 3.16227766}, {CALC_STAT_SIGMA_Y, 2.82842712}, {CALC_STAT_N, 5.0}, {CALC_STAT_B, 2.0}, {CALC_STAT_R, 1.0}};
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++) {
        double v = -1.0;
        TEST_ASSERT_TRUE(CalcStat_Var(&r, k[i].v, &v));
        TEST_ASSERT_DOUBLE_WITHIN(1e-6, k[i].want, v);
    }
}

/* After 1-Var only n, x̄, Sx, σx, Σx and Σx² have values (p. 7-11), even
 * if a regression ran before; before any calculation none has. */
static void test_variables_after_1var(void)
{
    StatData_t    d     = {0};
    StatResults_t r     = {0};
    double        xs[3] = {1.0, 2.0, 3.0};
    double        ys[3] = {1.0, 2.0, 4.0};
    double        v;
    fill_xy(&d, xs, ys, 3);
    TEST_ASSERT_FALSE(CalcStat_Var(&r, CALC_STAT_N, &v));

    TEST_ASSERT_EQUAL_INT(CALC_OK, CalcStat_ComputeLinReg(&d, &r));
    TEST_ASSERT_TRUE(CalcStat_Var(&r, CALC_STAT_A, &v));
    TEST_ASSERT_EQUAL_INT(CALC_OK, CalcStat_Compute1Var(&d, &r));
    for (int i = 0; i < CALC_STAT_VAR_COUNT; i++) {
        bool one_var = i == CALC_STAT_N || i == CALC_STAT_MEAN_X || i == CALC_STAT_SX ||
                       i == CALC_STAT_SIGMA_X || i == CALC_STAT_SUM_X || i == CALC_STAT_SUM_X2;
        TEST_ASSERT_EQUAL_MESSAGE(one_var, CalcStat_Var(&r, (CalcStatVar_t)i, &v),
                                  Calc_StatVarName((CalcStatVar_t)i));
    }
    TEST_ASSERT_TRUE(CalcStat_Var(&r, CALC_STAT_MEAN_X, &v));
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 17.0 / 7.0, v);   /* (1 + 4 + 12) / 7 */
}

static void test_clear(void)
{
    StatData_t d     = {0};
    double     xs[3] = {1.0, 2.0, 3.0};
    double     ys[3] = {4.0, 5.0, 6.0};
    fill_xy(&d, xs, ys, 3);

    CalcStat_Clear(&d);

    TEST_ASSERT_TRUE_MESSAGE(d.list_len == 0, "clear: list_len=0");
    TEST_ASSERT_TRUE_MESSAGE(d.list_x[0] == 0.0, "clear: list_x[0]=0");
    TEST_ASSERT_TRUE_MESSAGE(d.list_y[0] == 0.0, "clear: list_y[0]=0");
}

static void test_insert_row(void)
{
    double xs[3] = {1.0, 2.0, 3.0};
    double ys[3] = {10.0, 20.0, 30.0};

    /* Insert in the middle (before row 1) */
    StatData_t d = {0};
    fill_xy(&d, xs, ys, 3);
    bool ok = CalcStat_InsertRow(&d, 1);
    TEST_ASSERT_TRUE_MESSAGE(ok, "insert_mid: ok");
    TEST_ASSERT_TRUE_MESSAGE(d.list_len == 4, "insert_mid: list_len=4");
    TEST_ASSERT_TRUE_MESSAGE(d.list_x[0] == 1.0 && d.list_y[0] == 10.0, "insert_mid: row0 unchanged");
    TEST_ASSERT_TRUE_MESSAGE(d.list_x[1] == 0.0 && d.list_y[1] == 0.0, "insert_mid: row1 new (0,0)");
    TEST_ASSERT_TRUE_MESSAGE(d.list_x[2] == 2.0 && d.list_y[2] == 20.0, "insert_mid: row2 shifted");
    TEST_ASSERT_TRUE_MESSAGE(d.list_x[3] == 3.0 && d.list_y[3] == 30.0, "insert_mid: row3 shifted");

    /* Insert at row 0 (prepend) */
    StatData_t d2 = {0};
    fill_xy(&d2, xs, ys, 3);
    ok = CalcStat_InsertRow(&d2, 0);
    TEST_ASSERT_TRUE_MESSAGE(ok, "insert_head: ok");
    TEST_ASSERT_TRUE_MESSAGE(d2.list_len == 4, "insert_head: list_len=4");
    TEST_ASSERT_TRUE_MESSAGE(d2.list_x[0] == 0.0 && d2.list_y[0] == 0.0, "insert_head: row0 new");
    TEST_ASSERT_TRUE_MESSAGE(d2.list_x[1] == 1.0 && d2.list_y[1] == 10.0, "insert_head: row1=old row0");

    /* Insert at row == list_len (append) */
    StatData_t d3 = {0};
    fill_xy(&d3, xs, ys, 3);
    ok = CalcStat_InsertRow(&d3, 3);
    TEST_ASSERT_TRUE_MESSAGE(ok, "insert_tail: ok");
    TEST_ASSERT_TRUE_MESSAGE(d3.list_len == 4, "insert_tail: list_len=4");
    TEST_ASSERT_TRUE_MESSAGE(d3.list_x[3] == 0.0 && d3.list_y[3] == 0.0, "insert_tail: row3 new");
    TEST_ASSERT_TRUE_MESSAGE(d3.list_x[0] == 1.0, "insert_tail: row0 unchanged");

    /* Insert when at capacity: must return false */
    StatData_t d4 = {0};
    d4.list_len   = STAT_MAX_POINTS;
    ok            = CalcStat_InsertRow(&d4, 0);
    TEST_ASSERT_TRUE_MESSAGE(!ok, "insert_full: returns false");
    TEST_ASSERT_TRUE_MESSAGE(d4.list_len == STAT_MAX_POINTS, "insert_full: list_len unchanged");
}

static void test_delete_row(void)
{
    double xs[4] = {1.0, 2.0, 3.0, 4.0};
    double ys[4] = {10.0, 20.0, 30.0, 40.0};

    /* Delete middle row (row 1) */
    StatData_t d = {0};
    fill_xy(&d, xs, ys, 4);
    CalcStat_DeleteRow(&d, 1);
    TEST_ASSERT_TRUE_MESSAGE(d.list_len == 3, "delete_mid: list_len=3");
    TEST_ASSERT_TRUE_MESSAGE(d.list_x[0] == 1.0 && d.list_y[0] == 10.0, "delete_mid: row0 unchanged");
    TEST_ASSERT_TRUE_MESSAGE(d.list_x[1] == 3.0 && d.list_y[1] == 30.0, "delete_mid: row1=old row2");
    TEST_ASSERT_TRUE_MESSAGE(d.list_x[2] == 4.0 && d.list_y[2] == 40.0, "delete_mid: row2=old row3");

    /* Delete first row */
    StatData_t d2 = {0};
    fill_xy(&d2, xs, ys, 4);
    CalcStat_DeleteRow(&d2, 0);
    TEST_ASSERT_TRUE_MESSAGE(d2.list_len == 3, "delete_head: list_len=3");
    TEST_ASSERT_TRUE_MESSAGE(d2.list_x[0] == 2.0 && d2.list_y[0] == 20.0, "delete_head: row0=old row1");

    /* Delete last row */
    StatData_t d3 = {0};
    fill_xy(&d3, xs, ys, 4);
    CalcStat_DeleteRow(&d3, 3);
    TEST_ASSERT_TRUE_MESSAGE(d3.list_len == 3, "delete_tail: list_len=3");
    TEST_ASSERT_TRUE_MESSAGE(d3.list_x[2] == 3.0 && d3.list_y[2] == 30.0, "delete_tail: row2=old row2");

    /* Out-of-range row: no-op */
    StatData_t d4 = {0};
    fill_xy(&d4, xs, ys, 4);
    CalcStat_DeleteRow(&d4, 5);
    TEST_ASSERT_TRUE_MESSAGE(d4.list_len == 4, "delete_oob: no-op");
    CalcStat_DeleteRow(&d4, 4);
    TEST_ASSERT_TRUE_MESSAGE(d4.list_len == 4, "delete one past the end: no-op");

    /* A deleted row's old values stay past list_len; LinReg never reads them */
    double        xs5[4] = {1.0, 2.0, 3.0, 4.0}, ys5[4] = {3.0, 5.0, 7.0, 100.0};
    StatData_t    d5 = {0};
    StatResults_t r  = {0};
    fill_xy(&d5, xs5, ys5, 4);
    CalcStat_DeleteRow(&d5, 3);
    TEST_ASSERT_EQUAL_INT(CALC_OK, CalcStat_ComputeLinReg(&d5, &r));
    TEST_ASSERT_TRUE_MESSAGE(NEARF(r.reg_a, 1.0, 1e-9) && NEARF(r.reg_b, 2.0, 1e-9), "y = 1 + 2x, the deleted point unused");
}

/* --- main ----------------------------------------------------------------- */

void setUp(void)
{
    CalcContext_Init(CalcState_Get());   /* a fresh calculator for every test */
}

void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_1var_basic);
    RUN_TEST(test_1var_single);
    RUN_TEST(test_1var_empty);
    RUN_TEST(test_1var_bad_frequency);
    RUN_TEST(test_1var_freq_weighted);
    RUN_TEST(test_1var_zero_freq_skipped);
    RUN_TEST(test_1var_all_zero_freq);
    RUN_TEST(test_linreg_perfect);
    RUN_TEST(test_linreg_leaves_a_and_b);
    RUN_TEST(test_linreg_degenerate);
    RUN_TEST(test_linreg_too_few);
    RUN_TEST(test_lnreg);
    RUN_TEST(test_expreg);
    RUN_TEST(test_pwrreg_perfect);
    RUN_TEST(test_log_models_need_positive_values);
    RUN_TEST(test_sort_x);
    RUN_TEST(test_sort_y);
    RUN_TEST(test_ystat);
    RUN_TEST(test_variables_after_1var);
    RUN_TEST(test_clear);
    RUN_TEST(test_insert_row);
    RUN_TEST(test_delete_row);
    return UNITY_END();
}
