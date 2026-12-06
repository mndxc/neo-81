/**
 * @file    calc_engine.c
 * @brief   Calculator expression parser and evaluator.
 *
 * The public entry points (calc_engine.h). The work is in:
 *   calc_parse.c    string -> postfix tokens, in the TI-81 order of evaluation
 *   calc_eval.c     postfix -> result
 *   calc_matrix.c   matrix arithmetic
 *   calc_format.c   results and errors as the TI-81 shows them
 *
 * The engine keeps no state of its own: variables, matrices, ANS and the
 * MODE settings all come from the CalcContext_t the caller passes in.
 */

#include "calc_engine_internal.h"
#include <string.h>


void CalcContext_Init(CalcContext_t *ctx)
{
    memset(ctx, 0, sizeof(*ctx));
    for (int m = 0; m < CALC_MATRIX_COUNT; m++) {
        ctx->matrices[m].rows = 3;
        ctx->matrices[m].cols = 3;
    }
}

/*---------------------------------------------------------------------------
 * Public API
 *--------------------------------------------------------------------------*/

CalcError_t Calc_Parse(const CalcContext_t *ctx, const char *expr, bool param_mode,
                       ParsedExpr_t *out)
{
    if (ctx == NULL || out == NULL) return CALC_ERR_SYNTAX;
    out->nested.count = 0;
    out->error_offset = 0;
    CalcError_t err   = CalcParse_ToPostfix(ctx, expr, param_mode, &out->postfix, &out->nested,
                                            &out->error_offset);
    if (err != CALC_ERR_SYNTAX && err != CALC_ERR_OVERFLOW) out->error_offset = 0;
    return err;
}

CalcResult_t Calc_Eval(CalcContext_t *ctx, const ParsedExpr_t *parsed,
                       double x_val, double t_val)
{
    if (ctx == NULL || parsed == NULL) {
        CalcResult_t res = {0.0, CALC_OK, "", false, 0, 0};
        CalcEval_SetError(&res, CALC_ERR_SYNTAX, "Syntax error");
        return res;
    }
    return CalcEval_Rpn(ctx, (const TokenList_t *)&parsed->postfix, x_val, t_val,
                        &parsed->nested);
}

CalcResult_t Calc_Evaluate(CalcContext_t *ctx, const char *expr)
{
    return Calc_EvaluateAt(ctx, expr, ctx->vars['X' - 'A']);
}

CalcResult_t Calc_EvaluateAt(CalcContext_t *ctx, const char *expr, double x_val)
{
    CalcResult_t  res    = {0.0, CALC_OK, "", false, 0, 0};
    ParsedExpr_t *parsed = &ctx->work[0];
    parsed->nested.count = 0;
    CalcError_t err      = CalcParse_ToPostfix(ctx, expr, false, &parsed->postfix,
                                               &parsed->nested, &res.error_offset);
    if (err != CALC_OK) {
        CalcEval_SetError(&res, err, "Syntax error");
        if (err != CALC_ERR_SYNTAX && err != CALC_ERR_OVERFLOW) res.error_offset = 0;
        return res;
    }
    /* T is only the free variable inside a parametric equation; X₁t on the
     * Home screen evaluates it at the stored T */
    return Calc_Eval(ctx, parsed, x_val, ctx->vars['T' - 'A']);
}
