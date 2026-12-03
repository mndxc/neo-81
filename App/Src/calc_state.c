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

void CalcState_SetAnsMatrix(uint8_t matrix_idx)
{
    CalcContext_t *ctx = CalcState_Get();
    ctx->ans           = (double)matrix_idx;
    ctx->ans_is_matrix = true;
}
