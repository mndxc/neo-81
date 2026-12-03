/**
 * @file    calc_test_ctx.h
 * @brief   Shorthand for engine tests: evaluate against the calculator's
 *          context with ANS and the angle mode given per call.
 *
 * Each engine suite resets the context in setUp() with
 * CalcContext_Init(CalcState_Get()), so no state leaks between tests.
 */

#ifndef CALC_TEST_CTX_H
#define CALC_TEST_CTX_H

#include "calc_state.h"

static inline CalcContext_t *ctx_with(double ans, bool is_matrix, bool degrees)
{
    CalcContext_t *ctx = CalcState_Get();
    ctx->ans           = ans;
    ctx->ans_is_matrix = is_matrix;
    ctx->degrees       = degrees;
    return ctx;
}

/** Calc_Evaluate with ANS and the angle mode set first. */
static inline CalcResult_t eval_expr(const char *text, double ans, bool is_matrix,
                                     bool degrees)
{
    return Calc_Evaluate(ctx_with(ans, is_matrix, degrees), text);
}

/** Calc_EvaluateAt: the expression with X = x. */
static inline CalcResult_t eval_at(const char *text, double x, double ans, bool degrees)
{
    return Calc_EvaluateAt(ctx_with(ans, false, degrees), text, x);
}

/** Calc_Parse with ANS set first. */
static inline CalcError_t parse_expr(const char *text, double ans, bool is_matrix,
                                     bool param_mode, ParsedExpr_t *out)
{
    return Calc_Parse(ctx_with(ans, is_matrix, false), text, param_mode, out);
}

/** Calc_Eval in the given angle mode. */
static inline CalcResult_t eval_parsed(const ParsedExpr_t *p, double x, double t, bool degrees)
{
    CalcContext_t *ctx = CalcState_Get();
    ctx->degrees       = degrees;
    return Calc_Eval(ctx, p, x, t);
}

/** Function graph: parse with X left open; evaluate at x. */
static inline CalcError_t parse_graph(const char *text, double ans, ParsedExpr_t *out)
{
    return parse_expr(text, ans, false, false, out);
}
static inline CalcResult_t eval_graph(const ParsedExpr_t *p, double x, bool degrees)
{
    return eval_parsed(p, x, 0.0, degrees);
}

/** Parametric: parse with T left open; evaluate at t, X is the stored X. */
static inline CalcError_t parse_param(const char *text, double ans, ParsedExpr_t *out)
{
    return parse_expr(text, ans, false, true, out);
}
static inline CalcResult_t eval_param(const ParsedExpr_t *p, double t, bool degrees)
{
    return eval_parsed(p, CalcState_Get()->vars['X' - 'A'], t, degrees);
}

#endif /* CALC_TEST_CTX_H */
