/**
 * @file    calc_stat.h
 * @brief   Pure statistical math layer — 1-Var, regressions, sort, clear.
 *
 * No LVGL, HAL, or RTOS dependencies. All functions operate on StatData_t
 * and StatResults_t structs defined in app_common.h.
 */

#ifndef CALC_STAT_H
#define CALC_STAT_H

#include "app_common.h"
#include "calc_engine.h"

/**
 * @brief 1-Var (p. 7-7): n, x̄, Σx, Σx², Sx, σx, each X counted Y times.
 *
 * ERROR 18 (CALC_ERR_STAT) for fewer than two points or a Y that isn't a
 * whole number >= 0; ERROR 02 if every Y is 0 (p. B-4, B-6). Sets r->valid
 * on success; on an error @p r is unchanged. Regression fields untouched.
 */
CalcError_t CalcStat_Compute1Var(const StatData_t *d, StatResults_t *r);

/**
 * @brief The regressions (p. 7-8, 7-9): LinReg Y = a + bX, LnReg
 *        Y = a + b ln X, ExpReg Y = a b^X, PwrReg Y = a X^b.
 *
 * Each also sets the standard results with every point counted once, and
 * r->reg_a, reg_b, reg_r (Pearson r of the transformed data), last_model.
 * Errors (p. B-4 to B-6): fewer than two points ERROR 18; a vertical or
 * horizontal line ERROR 02; ln of an X or Y <= 0 (LnReg X, ExpReg Y,
 * PwrReg both) ERROR 04. On an error @p r is unchanged.
 */
CalcError_t CalcStat_ComputeLinReg(const StatData_t *d, StatResults_t *r);
CalcError_t CalcStat_ComputeLnReg(const StatData_t *d, StatResults_t *r);
CalcError_t CalcStat_ComputeExpReg(const StatData_t *d, StatResults_t *r);
CalcError_t CalcStat_ComputePwrReg(const StatData_t *d, StatResults_t *r);

/**
 * @brief Sort data pairs by x ascending (y follows x).
 */
void CalcStat_SortX(StatData_t *d);

/**
 * @brief Sort data pairs by y ascending (x follows y).
 */
void CalcStat_SortY(StatData_t *d);

/**
 * @brief Clear all data points (set list_len = 0, zero arrays).
 */
void CalcStat_Clear(StatData_t *d);

/**
 * @brief The value of statistics variable @p v (VARS, p. 7-10) into @p out;
 *        false if it has none: nothing calculated, or after 1-Var any but n,
 *        x̄, Sx, σx, Σx and Σx² (p. 7-11).
 */
bool CalcStat_Var(const StatResults_t *r, CalcStatVar_t v, double *out);

/**
 * @brief Insert a new (0,0) data point before position at_row.
 *
 * Shifts all rows from at_row onwards down by one. Returns false if the
 * list is already at STAT_MAX_POINTS capacity or at_row > list_len.
 */
bool CalcStat_InsertRow(StatData_t *d, uint8_t at_row);

/**
 * @brief Delete the data point at position row.
 *
 * Shifts all subsequent rows up by one. No-op if row >= list_len.
 */
void CalcStat_DeleteRow(StatData_t *d, uint8_t row);

#endif /* CALC_STAT_H */
