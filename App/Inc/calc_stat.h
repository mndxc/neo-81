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
 * @brief Y-variable statistics — Σy, Σy², Σxy, ȳ, Sy (sample), σy (population).
 *
 * These mirror the x-stat fields stored in StatResults_t but are computed
 * on-the-fly from the raw list_y array so that any precision fix applied to
 * CalcStat_Compute1Var automatically propagates to the y path.
 */
double CalcStat_SumY(const StatData_t *d);
double CalcStat_SumY2(const StatData_t *d);
double CalcStat_SumXY(const StatData_t *d);
double CalcStat_MeanY(const StatData_t *d);
double CalcStat_SxY(const StatData_t *d);
double CalcStat_SigmaY(const StatData_t *d);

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
