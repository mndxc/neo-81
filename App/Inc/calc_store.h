/**
 * @file    calc_store.h
 * @brief   Store instructions, "value→dest": the TI-81's STO▸ (guidebook p. 1-20).
 *
 * The home screen and programs run a store the same way: STO puts → into
 * the expression, the destination follows, and evaluating the whole line
 * stores the value. Destinations:
 *
 *   A–Z, θ          a variable
 *   [A] [B] [C]     a whole matrix: a matrix copies with its dimensions, a
 *                   number fills every element
 *   [A](r,c)        one element; r and c are expressions, 1 ≤ r, c ≤ the
 *                   matrix's dimensions
 *   {x}(n) {y}(n)   one statistics data point (CalcContext_t.stat_set)
 *   Arow ... Ccol   a matrix dimension, 1 to 6
 *   Dim{x}, Xmin ... Tstep  the data list's length, a RANGE variable
 *                   (CalcContext_t.sys_set)
 *
 * Errors follow the guidebook's table: a bad destination is ERROR 06, a
 * matrix stored where a number belongs ERROR 05, a subscript out of range
 * ERROR 16. Like Calc_Evaluate, a store does not touch ANS.
 */
#ifndef CALC_STORE_H
#define CALC_STORE_H

#include "calc_engine.h"

#define CALC_STORE_ARROW "\xE2\x86\x92"   /* → */

/** Where the store arrow starts in @p text (the last one), or NULL if @p text is not a store. */
const char *CalcStore_Find(const char *text);

/**
 * Evaluate @p text, storing the value when it is a store instruction.
 * Not a store: the same as Calc_Evaluate(). A store: the result is what was
 * stored, a number or, for a whole-matrix store, that matrix.
 */
CalcResult_t CalcStore_Execute(CalcContext_t *ctx, const char *text);

#endif /* CALC_STORE_H */
