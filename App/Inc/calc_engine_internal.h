/**
 * @file    calc_engine_internal.h
 * @brief   Shared by the maths engine's own files only (calc_parse.c,
 *          calc_eval.c, calc_matrix.c, calc_format.c, calc_engine.c): the
 *          token list, the TI-81's number rules and the operator table.
 *          Everything else uses calc_engine.h.
 */
#ifndef CALC_ENGINE_INTERNAL_H
#define CALC_ENGINE_INTERNAL_H

#include "calc_engine.h"
#include <stddef.h>

/* Display and range rules (guidebook p. 1-15, B-3) */
#define CALC_DISPLAY_DIGITS  10      /* significant digits shown */
#define CALC_STORED_DIGITS   13      /* significant digits the TI-81 keeps; used for comparisons */
#define CALC_SCI_LO          1e-3    /* Normal mode: non-zero |values| below this show in Sci */
#define CALC_RESULT_MAX      1e100   /* |result| >= this is ERROR 01 OVERFLOW */
#define CALC_RESULT_MIN      1e-99   /* |result| below this underflows to 0 */
#define CALC_SINGULARITY_EPS 1e-10   /* pivot threshold below which matrix is singular */
#define CALC_PI_VALUE        3.14159265358979323846

/* A list of tokens: infix after the tokenizer, postfix after the parser. */
typedef struct {
    MathToken_t tokens[CALC_MAX_TOKENS];
    uint8_t     count;
} TokenList_t;

_Static_assert(sizeof(TokenList_t) == sizeof(GraphEquation_t) &&
               offsetof(TokenList_t, count) == offsetof(GraphEquation_t, count),
               "a GraphEquation_t is a TokenList_t in postfix order");

/*---------------------------------------------------------------------------
 * Private helpers — operator properties
 *--------------------------------------------------------------------------*/

static inline bool is_operator(MathTokenType_t t)
{
    return (t == MATH_OP_ADD || t == MATH_OP_SUB ||
            t == MATH_OP_MUL || t == MATH_OP_DIV ||
            t == MATH_OP_POW || t == MATH_OP_NEG ||
            t == MATH_OP_EQ  || t == MATH_OP_NEQ ||
            t == MATH_OP_GT  || t == MATH_OP_GTE ||
            t == MATH_OP_LT  || t == MATH_OP_LTE ||
            t == MATH_OP_NPR || t == MATH_OP_NCR ||
            t == MATH_OP_IMUL_TIGHT || t == MATH_OP_IMUL_LOOSE);
    /* Note: MATH_OP_FACT is postfix unary — handled separately, not here */
}

static inline bool is_function(MathTokenType_t t)
{
    return (t == MATH_FUNC_SIN     || t == MATH_FUNC_COS     ||
            t == MATH_FUNC_TAN     || t == MATH_FUNC_ASIN    ||
            t == MATH_FUNC_ACOS    || t == MATH_FUNC_ATAN    ||
            t == MATH_FUNC_SINH    || t == MATH_FUNC_COSH    ||
            t == MATH_FUNC_TANH    || t == MATH_FUNC_ASINH   ||
            t == MATH_FUNC_ACOSH   || t == MATH_FUNC_ATANH   ||
            t == MATH_FUNC_LN      || t == MATH_FUNC_LOG     ||
            t == MATH_FUNC_SQRT    || t == MATH_FUNC_CBRT    ||
            t == MATH_FUNC_ABS     ||
            t == MATH_FUNC_EXP     || t == MATH_FUNC_ROUND   ||
            t == MATH_FUNC_IPART   || t == MATH_FUNC_FPART   ||
            t == MATH_FUNC_INT     ||
            t == MATH_FUNC_R_TO_P  || t == MATH_FUNC_P_TO_R  ||
            /* Matrix functions */
            t == MATH_FUNC_DET     || t == MATH_FUNC_ROWSWAP ||
            t == MATH_FUNC_ROWPLUS || t == MATH_FUNC_MROW    ||
            t == MATH_FUNC_MROWPLUS ||
            t == MATH_FUNC_NDERIV  ||
            t == MATH_FUNC_LIST_X  || t == MATH_FUNC_LIST_Y);
}

/* Functions whose '(' is part of their name and that take an argument list:
 * round(, R>P(, nDeriv(, rowSwap(... Every other function is a prefix
 * function, like negation: "sin 45", "√5", "det [A]". */
static inline bool is_call_function(MathTokenType_t t)
{
    return (t == MATH_FUNC_ROUND   || t == MATH_FUNC_R_TO_P  || t == MATH_FUNC_P_TO_R ||
            t == MATH_FUNC_NDERIV  || t == MATH_FUNC_ROWSWAP || t == MATH_FUNC_ROWPLUS ||
            t == MATH_FUNC_MROW    || t == MATH_FUNC_MROWPLUS ||
            t == MATH_FUNC_LIST_X  || t == MATH_FUNC_LIST_Y);
}

static inline bool is_prefix(MathTokenType_t t)
{
    return t == MATH_OP_NEG || (is_function(t) && !is_call_function(t));
}

/* Priority, higher binds tighter. The TI-81's order of evaluation
 * (guidebook p. 1-8), after postfix operators (x², !, °), which the parser
 * applies at once:
 *   7  ^
 *   6  implied multiplication before a number, variable or matrix (2π, 4B)
 *   5  prefix functions and negation (sin, √, log, -)
 *   4  other implied multiplication (3log 4, 2(1+2))
 *   3  nPr, nCr
 *   2  *, /
 *   1  +, -
 *   0  relations (=, ≠, <, ...) */
static inline int precedence(MathTokenType_t t)
{
    if (is_prefix(t)) return 5;
    switch (t) {
    case MATH_OP_POW:        return 7;
    case MATH_OP_IMUL_TIGHT: return 6;
    case MATH_OP_IMUL_LOOSE: return 4;
    case MATH_OP_NPR:
    case MATH_OP_NCR:        return 3;
    case MATH_OP_MUL:
    case MATH_OP_DIV:        return 2;
    case MATH_OP_ADD:
    case MATH_OP_SUB:        return 1;
    case MATH_OP_EQ:  case MATH_OP_NEQ:
    case MATH_OP_GT:  case MATH_OP_GTE:
    case MATH_OP_LT:  case MATH_OP_LTE: return 0;
    default:                 return -1;
    }
}

static inline bool is_right_assoc(MathTokenType_t t)
{
    return t == MATH_OP_POW;
}

/*---------------------------------------------------------------------------
 * calc_parse.c — string to postfix: tokenize, insert implied ×, shunting-yard
 *--------------------------------------------------------------------------*/

/** Parse @p expr to postfix in @p out; an nDeriv( argument goes to @p nderiv_out.
 *  @p err_offset (may be NULL) receives the byte offset of a syntax error. */
CalcError_t CalcParse_ToPostfix(const CalcContext_t *ctx, const char *expr,
                                bool param_mode, GraphEquation_t *out,
                                GraphEquation_t *nderiv_out, uint16_t *err_offset);

/*---------------------------------------------------------------------------
 * calc_eval.c — postfix to a result
 *--------------------------------------------------------------------------*/

/** Evaluate postfix @p rpn with X = @p x_val and T = @p t_val. */
CalcResult_t CalcEval_Rpn(CalcContext_t *ctx, const TokenList_t *rpn,
                          double x_val, double t_val, const GraphEquation_t *nderiv_eq);

/** Set @p res to error @p code with message @p msg. */
void CalcEval_SetError(CalcResult_t *res, CalcError_t code, const char *msg);

/*---------------------------------------------------------------------------
 * calc_matrix.c — matrix arithmetic (guidebook chapter 6). Functions that
 * can fail return false (dimension mismatch, singular matrix).
 *--------------------------------------------------------------------------*/

double CalcMatrix_Det(const CalcMatrix_t *m);
void CalcMatrix_Transpose(const CalcMatrix_t *src, CalcMatrix_t *dst);
void CalcMatrix_RowSwap(const CalcMatrix_t *src, int r1, int r2, CalcMatrix_t *dst);
void CalcMatrix_RowPlus(const CalcMatrix_t *src, int r1, int r2, CalcMatrix_t *dst);
void CalcMatrix_MRow(double k, const CalcMatrix_t *src, int r, CalcMatrix_t *dst);
void CalcMatrix_MRowPlus(double k, const CalcMatrix_t *src, int r1, int r2, CalcMatrix_t *dst);
bool CalcMatrix_Add(const CalcMatrix_t *a, const CalcMatrix_t *b, CalcMatrix_t *dst);
bool CalcMatrix_Sub(const CalcMatrix_t *a, const CalcMatrix_t *b, CalcMatrix_t *dst);
bool CalcMatrix_Mul(const CalcMatrix_t *a, const CalcMatrix_t *b, CalcMatrix_t *dst);
void CalcMatrix_Scale(double k, const CalcMatrix_t *m, CalcMatrix_t *dst);
void CalcMatrix_Negate(const CalcMatrix_t *m, CalcMatrix_t *dst);
bool CalcMatrix_Invert(const CalcMatrix_t *m, CalcMatrix_t *dst);

#endif /* CALC_ENGINE_INTERNAL_H */
