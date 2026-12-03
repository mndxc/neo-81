/**
 * @file    calc_state.h
 * @brief   The calculator's one CalcContext_t: variables, matrices, ANS and
 *          MODE settings, shared by the home screen, programs, graphs and
 *          saved data.
 *
 * The engine itself takes a context argument and keeps nothing; this module
 * owns the instance the firmware runs on. Tests reset it with
 * CalcContext_Init(CalcState_Get()) or make a context of their own.
 */

#ifndef CALC_STATE_H
#define CALC_STATE_H

#include "calc_engine.h"

/** The firmware's context. Never NULL. */
CalcContext_t *CalcState_Get(void);

/** ANS becomes a number. */
void CalcState_SetAnsValue(double value);

/** ANS becomes a matrix: index into matrices[], 3 for a computed result. */
void CalcState_SetAnsMatrix(uint8_t matrix_idx);

#endif /* CALC_STATE_H */
