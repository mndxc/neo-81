/**
 * @file    calc_state.c
 * @brief   The calculator's one CalcContext_t (see calc_state.h).
 */

#include "calc_state.h"

static CalcContext_t s_ctx;
static bool          s_ready;

CalcContext_t *CalcState_Get(void)
{
    if (!s_ready) {
        CalcContext_Init(&s_ctx);
        s_ready = true;
    }
    return &s_ctx;
}

void CalcState_SetAnsValue(double value)
{
    CalcContext_t *ctx = CalcState_Get();
    ctx->ans           = value;
    ctx->ans_is_matrix = false;
}

/* Ans is a copy of the result, not [A] itself: changing [A] later, or the
 * next expression's temporary matrix, leaves it as it was (p. 6-5). */
void CalcState_SetAnsMatrix(uint8_t matrix_idx)
{
    CalcContext_t *ctx = CalcState_Get();
    if (matrix_idx < CALC_MATRIX_COUNT && matrix_idx != CALC_MATRIX_ANS)
        ctx->matrices[CALC_MATRIX_ANS] = ctx->matrices[matrix_idx];
    ctx->ans           = (double)CALC_MATRIX_ANS;
    ctx->ans_is_matrix = true;
}
