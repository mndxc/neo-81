/**
 * @file    calc_stat.c
 * @brief   Pure statistical math layer — 1-Var, regressions, sort, clear.
 *
 * No LVGL, HAL, or RTOS dependencies. Operates only on StatData_t /
 * StatResults_t: a regression's a and b are the VARS LR variables
 * (p. 7-9), not the user's A and B. Errors are the guidebook's (p. B-4 to
 * B-6); on an error the results are left as they were.
 */

#include "calc_stat.h"
#include "calc_engine.h"   /* CalcError_t */
#include <math.h>
#include <string.h>

/*---------------------------------------------------------------------------
 * Internal helpers
 *---------------------------------------------------------------------------*/

/**
 * @brief Least-squares line v = intercept + slope*u, and Pearson r.
 *        A vertical or horizontal line is ERROR 02 (p. B-4): there is no
 *        slope, or r divides by zero.
 */
static CalcError_t linreg_raw(const double *u, const double *v, uint8_t n,
                              double *slope, double *intercept, double *r_out)
{
    double sum_u = 0.0, sum_v = 0.0, sum_uu = 0.0, sum_uv = 0.0, sum_vv = 0.0;
    for (uint8_t i = 0; i < n; i++) {
        sum_u += u[i];
        sum_v += v[i];
        sum_uu += u[i] * u[i];
        sum_uv += u[i] * v[i];
        sum_vv += v[i] * v[i];
    }

    double fn   = (double)n;
    double ss_u = fn * sum_uu - sum_u * sum_u;
    double ss_v = fn * sum_vv - sum_v * sum_v;
    if (!(ss_u > 1e-12 * fn * sum_uu) || !(ss_v > 1e-12 * fn * sum_vv)) return CALC_ERR_DIV_ZERO;

    *slope     = (fn * sum_uv - sum_u * sum_v) / ss_u;
    *intercept = (sum_v - *slope * sum_u) / fn;
    *r_out     = (fn * sum_uv - sum_u * sum_v) / sqrt(ss_u * ss_v);
    return CALC_OK;
}

/* n, Σx, Σx², x̄, Sx and σx, each point counted @p freq[i] times (NULL: once). */
static void x_summary(const StatData_t *d, const double *freq, StatResults_t *r)
{
    double n = 0.0, sx = 0.0, sx2 = 0.0;
    for (uint8_t i = 0; i < d->list_len; i++) {
        double f = freq ? freq[i] : 1.0;
        n += f;
        sx += d->list_x[i] * f;
        sx2 += d->list_x[i] * d->list_x[i] * f;
    }
    r->n      = n;
    r->sum_x  = sx;
    r->sum_x2 = sx2;
    r->mean_x = sx / n;
    double ss = sx2 - sx * sx / n;   /* Σf·(x - x̄)² */
    if (ss < 0.0) ss = 0.0;
    r->sx      = (n > 1.0) ? sqrt(ss / (n - 1.0)) : 0.0;
    r->sigma_x = sqrt(ss / n);
}

/* A regression (p. 7-8): the line through (u, v), the standard results with
 * each point counted once, and the model's a and b: e^ of the fitted
 * intercept or slope when @p exp_a / @p exp_b. */
static CalcError_t regression(const StatData_t *d, const double *u, const double *v,
                              StatResults_t *r, uint8_t model, bool exp_a, bool exp_b)
{
    double      slope, intercept, rval;
    CalcError_t err = linreg_raw(u, v, d->list_len, &slope, &intercept, &rval);
    if (err != CALC_OK) return err;
    x_summary(d, NULL, r);
    r->reg_a      = exp_a ? exp(intercept) : intercept;
    r->reg_b      = exp_b ? exp(slope) : slope;
    r->reg_r      = rval;
    r->last_model = model;
    r->valid      = true;
    return CALC_OK;
}

/* ln of each value; one <= 0 is ERROR 04, as ln is on the Home screen. */
static CalcError_t ln_all(const double *in, double *out, uint8_t n)
{
    for (uint8_t i = 0; i < n; i++) {
        if (!(in[i] > 0.0)) return CALC_ERR_DOMAIN;
        out[i] = log(in[i]);
    }
    return CALC_OK;
}

/*---------------------------------------------------------------------------
 * Public API
 *---------------------------------------------------------------------------*/

CalcError_t CalcStat_Compute1Var(const StatData_t *d, StatResults_t *r)
{
    /* p. B-6: at least two points, and each Y (the frequency of its X,
     * p. 7-3) a whole number >= 0. */
    if (d->list_len < 2) return CALC_ERR_STAT;
    for (uint8_t i = 0; i < d->list_len; i++)
        if (!(d->list_y[i] >= 0.0) || d->list_y[i] != floor(d->list_y[i])) return CALC_ERR_STAT;
    double n = 0.0;
    for (uint8_t i = 0; i < d->list_len; i++)
        n += d->list_y[i];
    if (n == 0.0) return CALC_ERR_DIV_ZERO;   /* every frequency 0: x̄ is 0/0 */

    x_summary(d, d->list_y, r);
    r->valid = true;
    return CALC_OK;
}

CalcError_t CalcStat_ComputeLinReg(const StatData_t *d, StatResults_t *r)
{
    if (d->list_len < 2) return CALC_ERR_STAT;
    return regression(d, d->list_x, d->list_y, r, 0, false, false);   /* Y = a + bX */
}

CalcError_t CalcStat_ComputeLnReg(const StatData_t *d, StatResults_t *r)
{
    if (d->list_len < 2) return CALC_ERR_STAT;
    double      u[STAT_MAX_POINTS];
    CalcError_t err = ln_all(d->list_x, u, d->list_len);
    if (err != CALC_OK) return err;
    return regression(d, u, d->list_y, r, 1, false, false);   /* Y = a + b ln X */
}

CalcError_t CalcStat_ComputeExpReg(const StatData_t *d, StatResults_t *r)
{
    if (d->list_len < 2) return CALC_ERR_STAT;
    double      v[STAT_MAX_POINTS];
    CalcError_t err = ln_all(d->list_y, v, d->list_len);
    if (err != CALC_OK) return err;
    return regression(d, d->list_x, v, r, 2, true, true);   /* Y = a b^X */
}

CalcError_t CalcStat_ComputePwrReg(const StatData_t *d, StatResults_t *r)
{
    if (d->list_len < 2) return CALC_ERR_STAT;
    double      u[STAT_MAX_POINTS], v[STAT_MAX_POINTS];
    CalcError_t err = ln_all(d->list_x, u, d->list_len);
    if (err == CALC_OK) err = ln_all(d->list_y, v, d->list_len);
    if (err != CALC_OK) return err;
    return regression(d, u, v, r, 3, true, false);   /* Y = a X^b */
}

void CalcStat_SortX(StatData_t *d)
{
    /* Insertion sort — pairs travel together */
    for (uint8_t i = 1; i < d->list_len; i++) {
        double  kx = d->list_x[i], ky = d->list_y[i];
        int16_t j = (int16_t)i - 1;
        while (j >= 0 && d->list_x[j] > kx) {
            d->list_x[j + 1] = d->list_x[j];
            d->list_y[j + 1] = d->list_y[j];
            j--;
        }
        d->list_x[j + 1] = kx;
        d->list_y[j + 1] = ky;
    }
}

void CalcStat_SortY(StatData_t *d)
{
    for (uint8_t i = 1; i < d->list_len; i++) {
        double  kx = d->list_x[i], ky = d->list_y[i];
        int16_t j = (int16_t)i - 1;
        while (j >= 0 && d->list_y[j] > ky) {
            d->list_x[j + 1] = d->list_x[j];
            d->list_y[j + 1] = d->list_y[j];
            j--;
        }
        d->list_x[j + 1] = kx;
        d->list_y[j + 1] = ky;
    }
}

void CalcStat_Clear(StatData_t *d)
{
    memset(d, 0, sizeof(*d));
}

/*---------------------------------------------------------------------------
 * Y-variable statistics — mirrors the x-stat fields in StatResults_t but
 * computed on-the-fly from the raw list_y array.
 *---------------------------------------------------------------------------*/

double CalcStat_SumY(const StatData_t *d)
{
    double s = 0.0;
    for (uint8_t i = 0; i < d->list_len; i++)
        s += d->list_y[i];
    return s;
}

double CalcStat_SumY2(const StatData_t *d)
{
    double s = 0.0;
    for (uint8_t i = 0; i < d->list_len; i++)
        s += d->list_y[i] * d->list_y[i];
    return s;
}

double CalcStat_SumXY(const StatData_t *d)
{
    double s = 0.0;
    for (uint8_t i = 0; i < d->list_len; i++)
        s += d->list_x[i] * d->list_y[i];
    return s;
}

double CalcStat_MeanY(const StatData_t *d)
{
    if (d->list_len == 0) return 0.0;
    return CalcStat_SumY(d) / (double)d->list_len;
}

double CalcStat_SxY(const StatData_t *d)
{
    int n = (int)d->list_len;
    if (n < 2) return 0.0;
    double my = CalcStat_MeanY(d);
    double v  = (CalcStat_SumY2(d) - (double)n * my * my) / (double)(n - 1);
    return sqrt(v < 0.0 ? 0.0 : v);
}

double CalcStat_SigmaY(const StatData_t *d)
{
    int n = (int)d->list_len;
    if (n < 1) return 0.0;
    double my = CalcStat_MeanY(d);
    double v  = (CalcStat_SumY2(d) - (double)n * my * my) / (double)n;
    return sqrt(v < 0.0 ? 0.0 : v);
}

/*---------------------------------------------------------------------------
 * Row insert / delete  (used by the DATA editor for INS/DEL key handling)
 *---------------------------------------------------------------------------*/

bool CalcStat_InsertRow(StatData_t *d, uint8_t at_row)
{
    if (d->list_len >= STAT_MAX_POINTS) return false;
    if (at_row > d->list_len) return false;
    for (int i = (int)d->list_len; i > (int)at_row; i--) {
        d->list_x[i] = d->list_x[i - 1];
        d->list_y[i] = d->list_y[i - 1];
    }
    d->list_x[at_row] = 0.0;
    d->list_y[at_row] = 0.0;
    d->list_len++;
    return true;
}

void CalcStat_DeleteRow(StatData_t *d, uint8_t row)
{
    if (row >= d->list_len) return;
    for (int i = (int)row; i < (int)d->list_len - 1; i++) {
        d->list_x[i] = d->list_x[i + 1];
        d->list_y[i] = d->list_y[i + 1];
    }
    d->list_len--;
}
