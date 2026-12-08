/**
 * @file    calc_eval.c
 * @brief   The maths engine, stage 2: evaluates postfix tokens on a stack,
 *          with the TI-81's range and domain rules (guidebook p. B-3).
 */

#include "calc_engine_internal.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>

/*---------------------------------------------------------------------------
 * Stage 2b — PRB math helpers
 *--------------------------------------------------------------------------*/

/* Round a user-supplied value to int without undefined behaviour: values far
 * outside int range clamp to a large out-of-range index that callers reject. */
static int round_to_int(double v)
{
    if (!(v > -1e9)) return -1000000000;   /* also catches NaN */
    if (v > 1e9) return 1000000000;
    return (int)round(v);
}

/* Round to the 13 significant digits the TI-81 stores (guidebook B-3). */
static double round_to_stored_digits(double v)
{
    char tmp[32];
    snprintf(tmp, sizeof(tmp), "%.*e", CALC_STORED_DIGITS - 1, v);
    return strtod(tmp, NULL);
}

/* True if v is a whole number in [0, max]; the TI-81's rule for n!, nPr, nCr. */
static bool is_count(double v, double max)
{
    return v >= 0.0 && v <= max && v == floor(v);
}

/* n! for 0 <= n <= 69 (70! is past 1E100). */
static double calc_factorial(int n)
{
    if (n < 0) return (double)NAN;
    if (n == 0) return 1.0;
    double r = 1.0;
    for (int i = 2; i <= n; i++)
        r *= (double)i;
    return r;
}

/* P(n, r) = n * (n-1) * ... * (n-r+1) */
static double calc_npr(int n, int r)
{
    if (n < 0 || r < 0 || r > n) return (double)NAN;
    double result = 1.0;
    for (int i = n; i > n - r && result < CALC_RESULT_MAX; i--)   /* stop early: big n would hang */
        result *= (double)i;
    return result;
}

/* C(n, r) = P(n, r) / r! */
static double calc_ncr(int n, int r)
{
    if (n < 0 || r < 0 || r > n) return (double)NAN;
    if (r > n - r) r = n - r;  /* use smaller side */
    double result = 1.0;
    for (int i = 0; i < r && result < CALC_RESULT_MAX; i++)   /* grows monotonically up to r = n/2 */
        result = result * (double)(n - i) / (double)(i + 1);
    return result;
}

/*---------------------------------------------------------------------------
 * Stage 3 — RPN evaluator dispatch helpers
 *--------------------------------------------------------------------------*/

void CalcEval_SetError(CalcResult_t *res, CalcError_t code, const char *msg)
{
    res->error = code;
    strncpy(res->error_msg, msg, sizeof(res->error_msg) - 1);
    res->error_msg[sizeof(res->error_msg) - 1] = '\0';
}

/* TI-81 number range (guidebook B-3): |x| >= 1E100 is ERROR 01, |x| < 1E-99
 * underflows to 0. NaN only arises from an operation outside its domain. */
static bool rpn_check_range(double *v, CalcResult_t *res)
{
    if (isnan(*v)) {
        CalcEval_SetError(res, CALC_ERR_DOMAIN, "Domain error");
        return false;
    }
    if (fabs(*v) >= CALC_RESULT_MAX) {
        CalcEval_SetError(res, CALC_ERR_RESULT_OVERFLOW, "Overflow");
        return false;
    }
    if (fabs(*v) < CALC_RESULT_MIN) *v = 0.0;
    return true;
}

static inline bool rpn_push(double *stack, bool *is_matrix, int *top,
                            double val, bool mat, CalcResult_t *res)
{
    if (*top >= CALC_MAX_STACK - 1) {
        CalcEval_SetError(res, CALC_ERR_OVERFLOW, "Stack overflow");
        return false;
    }
    stack[++(*top)] = val;
    is_matrix[*top] = mat;
    return true;
}

/* Matrix-specific operations: transpose, det, row ops, round, matrix arithmetic.
 *
 * A matrix on the stack is its slot number. An operation that makes a matrix
 * writes it to the one temporary matrix (CALC_MATRIX_TEMP), as on the TI-81
 * (p. 6-6): an expression whose result still waits on the stack while a
 * second one is made is ERROR 07 MEMORY. Ans (CALC_MATRIX_ANS) is its own
 * slot, so [A]^-1 then Ans*[B]^-1 works, as the guidebook advises. Shapes
 * that don't suit the operation are ERROR 05 MATH (p. 6-7, B-2). */

#define MAT_ERR(res, code, msg)                  \
    do {                                         \
        CalcEval_SetError((res), (code), (msg)); \
        return false;                            \
    } while (0)

static bool is_slot(int idx) { return idx >= 0 && idx < CALC_MATRIX_COUNT; }

/* Put @p out in the temporary matrix and on the stack at @p top. */
static bool mat_result(CalcMatrix_t *mats, const CalcMatrix_t *out, double *stack, bool *is_matrix, int top,
                       CalcResult_t *res)
{
    for (int i = 0; i < top; i++)
        if (is_matrix[i] && round_to_int(stack[i]) == CALC_MATRIX_TEMP)
            MAT_ERR(res, CALC_ERR_OVERFLOW, "One temporary matrix");
    mats[CALC_MATRIX_TEMP] = *out;
    stack[top]             = (double)CALC_MATRIX_TEMP;
    is_matrix[top]         = true;
    return true;
}

static bool eval_mat_transpose(CalcMatrix_t *mats, double *stack, bool *is_matrix, int *top, CalcResult_t *res)
{
    if (*top < 0 || !is_matrix[*top]) MAT_ERR(res, CALC_ERR_SYNTAX, "Syntax error");
    int idx = round_to_int(stack[*top]);
    if (!is_slot(idx)) MAT_ERR(res, CALC_ERR_DOMAIN, "Bad matrix index");
    CalcMatrix_t out;
    CalcMatrix_Transpose(&mats[idx], &out);
    return mat_result(mats, &out, stack, is_matrix, *top, res);
}

static bool eval_mat_det(CalcMatrix_t *mats, double *stack, bool *is_matrix, int *top, CalcResult_t *res)
{
    if (*top < 0 || !is_matrix[*top]) MAT_ERR(res, CALC_ERR_SYNTAX, "Syntax error");
    int idx = round_to_int(stack[*top]);
    if (!is_slot(idx)) MAT_ERR(res, CALC_ERR_DOMAIN, "Bad matrix index");
    const CalcMatrix_t *dm = &mats[idx];
    if (dm->rows != dm->cols) MAT_ERR(res, CALC_ERR_MATRIX_OP, "det: need square");
    stack[*top]     = CalcMatrix_Det(dm);
    is_matrix[*top] = false;
    return true;
}

/* The row operations (p. 6-8, 6-9). @p nargs is 3 (RowSwap, Row+, *Row) or
 * 4 (*Row+); the scalar comes first for *Row and *Row+. */
static bool eval_mat_row_op(CalcMatrix_t *mats, MathTokenType_t type, double *stack, bool *is_matrix, int *top,
                            CalcResult_t *res)
{
    bool scalar = (type == MATH_FUNC_MROW || type == MATH_FUNC_MROWPLUS);
    int  rows   = (type == MATH_FUNC_MROW) ? 1 : 2;
    int  nargs  = (int)scalar + 1 + rows;
    if (*top < nargs - 1) MAT_ERR(res, CALC_ERR_SYNTAX, "Syntax error");
    int base = *top - nargs + 1;   /* the first argument */
    *top     = base;
    int m    = base + (int)scalar; /* the matrix argument */
    int r1   = round_to_int(stack[m + 1]) - 1;   /* 1-based -> 0-based */
    int r2   = (rows == 2) ? round_to_int(stack[m + 2]) - 1 : r1;
    int idx  = round_to_int(stack[m]);
    if (!is_matrix[m] || (scalar && is_matrix[base]) || !is_slot(idx))
        MAT_ERR(res, CALC_ERR_SYNTAX, "Syntax error");
    const CalcMatrix_t *src = &mats[idx];
    if (r1 < 0 || r1 >= src->rows || r2 < 0 || r2 >= src->rows)
        MAT_ERR(res, CALC_ERR_DOMAIN, "Bad row index");
    double       k = stack[base];
    CalcMatrix_t out;
    if (type == MATH_FUNC_ROWSWAP) CalcMatrix_RowSwap(src, r1, r2, &out);
    else if (type == MATH_FUNC_ROWPLUS) CalcMatrix_RowPlus(src, r1, r2, &out);
    else if (type == MATH_FUNC_MROW) CalcMatrix_MRow(k, src, r1, &out);
    else CalcMatrix_MRowPlus(k, src, r1, r2, &out);
    return mat_result(mats, &out, stack, is_matrix, base, res);
}

/* @p x rounded to @p decimals places; NaN decimals (Round( with one
 * argument) is ten significant digits (p. 2-6). */
static double round_to(double x, double decimals)
{
    if (isnan(decimals)) {
        if (x == 0.0 || !isfinite(x)) return x;
        decimals = 9.0 - floor(log10(fabs(x)));
    }
    double factor = pow(10.0, decimals);
    return round(x * factor) / factor;
}

static bool eval_mat_round(CalcMatrix_t *mats, double *stack, bool *is_matrix, int *top, CalcResult_t *res)
{
    if (*top < 1) MAT_ERR(res, CALC_ERR_SYNTAX, "Syntax error");
    double decimals = stack[(*top)--];
    if (!is_matrix[*top]) {
        stack[*top] = round_to(stack[*top], decimals);
        return true;
    }
    int idx = round_to_int(stack[*top]);
    if (!is_slot(idx)) MAT_ERR(res, CALC_ERR_DOMAIN, "Bad matrix index");
    CalcMatrix_t out = mats[idx];
    for (int r = 0; r < out.rows; r++)
        for (int c = 0; c < out.cols; c++)
            out.data[r][c] = round_to(out.data[r][c], decimals);
    return mat_result(mats, &out, stack, is_matrix, *top, res);
}

static bool eval_mat_arith(CalcMatrix_t *mats, MathTokenType_t type, double *stack, bool *is_matrix, int *top,
                           CalcResult_t *res)
{
    if (*top < 1) MAT_ERR(res, CALC_ERR_SYNTAX, "Syntax error");
    bool         b_mat = is_matrix[*top];
    bool         a_mat = is_matrix[*top - 1];
    double       bv    = stack[(*top)--];
    double       av    = stack[*top];
    CalcMatrix_t out;
    if (a_mat && b_mat) {
        int ia = round_to_int(av), ib = round_to_int(bv);
        if (!is_slot(ia) || !is_slot(ib)) MAT_ERR(res, CALC_ERR_DOMAIN, "Bad matrix index");
        bool ok = (type == MATH_OP_ADD)   ? CalcMatrix_Add(&mats[ia], &mats[ib], &out)
                  : (type == MATH_OP_SUB) ? CalcMatrix_Sub(&mats[ia], &mats[ib], &out)
                                          : CalcMatrix_Mul(&mats[ia], &mats[ib], &out);
        if (!ok) MAT_ERR(res, CALC_ERR_MATRIX_OP, "Dimension mismatch");
    } else if (type == MATH_OP_MUL) {
        double k   = a_mat ? bv : av;
        int    idx = round_to_int(a_mat ? av : bv);
        if (!is_slot(idx)) MAT_ERR(res, CALC_ERR_DOMAIN, "Bad matrix index");
        CalcMatrix_Scale(k, &mats[idx], &out);
    } else {
        MAT_ERR(res, CALC_ERR_MATRIX_OP, "Matrix op error");   /* a matrix plus a number */
    }
    return mat_result(mats, &out, stack, is_matrix, *top, res);
}

static bool eval_mat_negate(CalcMatrix_t *mats, double *stack, bool *is_matrix, int *top, CalcResult_t *res)
{
    if (*top < 0 || !is_matrix[*top]) MAT_ERR(res, CALC_ERR_SYNTAX, "Syntax error");
    int idx = round_to_int(stack[*top]);
    if (!is_slot(idx)) MAT_ERR(res, CALC_ERR_DOMAIN, "Bad matrix index");
    CalcMatrix_t out;
    CalcMatrix_Negate(&mats[idx], &out);
    return mat_result(mats, &out, stack, is_matrix, *top, res);
}

static bool eval_mat_pow(CalcMatrix_t *mats, double *stack, bool *is_matrix, int *top, CalcResult_t *res)
{
    if (*top < 1) MAT_ERR(res, CALC_ERR_SYNTAX, "Syntax error");
    double exp_val = stack[(*top)--];
    int    idx     = round_to_int(stack[*top]);
    if (!is_matrix[*top] || !is_slot(idx)) MAT_ERR(res, CALC_ERR_SYNTAX, "Syntax error");
    const CalcMatrix_t *src = &mats[idx];
    if (src->rows != src->cols) MAT_ERR(res, CALC_ERR_MATRIX_OP, "Matrix must be square");
    int          exp_int = round_to_int(exp_val);
    CalcMatrix_t out;
    if (exp_int == -1) {
        if (!CalcMatrix_Invert(src, &out)) MAT_ERR(res, CALC_ERR_MATRIX_OP, "Singular matrix");
    } else if (exp_int == 2) {
        CalcMatrix_Mul(src, src, &out);
    } else {
        MAT_ERR(res, CALC_ERR_DOMAIN, "Matrix exponent not supported");
    }
    return mat_result(mats, &out, stack, is_matrix, *top, res);
}

#undef MAT_ERR

static bool eval_matrix_func(CalcMatrix_t *mats, MathTokenType_t type,
                             double *stack, bool *is_matrix, int *top,
                             CalcResult_t *res)
{
    if (type == MATH_OP_TRANSPOSE) return eval_mat_transpose(mats, stack, is_matrix, top, res);
    if (type == MATH_FUNC_DET) return eval_mat_det(mats, stack, is_matrix, top, res);
    if (type == MATH_FUNC_ROWSWAP || type == MATH_FUNC_ROWPLUS || type == MATH_FUNC_MROW ||
        type == MATH_FUNC_MROWPLUS)
        return eval_mat_row_op(mats, type, stack, is_matrix, top, res);
    if (type == MATH_FUNC_ROUND) return eval_mat_round(mats, stack, is_matrix, top, res);
    return eval_mat_arith(mats, type, stack, is_matrix, top, res);
}

/* sin, cos, tan of x radians. At a multiple of π/2 (to 12 digits) the
 * result is exact, as on the TI-81: sin π = 0, not 1.2E-16, and tan 90° is a
 * domain error rather than 1.6E16. Returns false only for that tan case. */
static bool eval_trig(MathTokenType_t type, double x, double *out)
{
    double q = x / (CALC_PI_VALUE / 2.0);
    double k = round(q);
    if (fabs(q - k) <= 1e-12 * fmax(1.0, fabs(q)) && fabs(k) < 1e15) {
        int                 quarter  = (int)fmod(fmod(k, 4.0) + 4.0, 4.0);   /* 0..3 */
        static const double sin_q[4] = {0.0, 1.0, 0.0, -1.0};
        static const double cos_q[4] = {1.0, 0.0, -1.0, 0.0};
        if (type == MATH_FUNC_SIN) {
            *out = sin_q[quarter];
            return true;
        }
        if (type == MATH_FUNC_COS) {
            *out = cos_q[quarter];
            return true;
        }
        if (quarter % 2 != 0) return false;                   /* tan of an odd multiple of 90° */
        *out = 0.0;
        return true;
    }
    *out = (type == MATH_FUNC_SIN) ? sin(x) : (type == MATH_FUNC_COS) ? cos(x)
                                                                      : tan(x);
    return true;
}

/* Scalar unary operators and single-argument math functions. */
static bool eval_unary_func(const CalcContext_t *ctx, MathTokenType_t type,
                            double *stack, bool *is_matrix, int *top,
                            double deg_factor, CalcResult_t *res)
{
#define MERR(code, msg)                        \
    do {                                       \
        CalcEval_SetError(res, (code), (msg)); \
        return false;                          \
    } while (0)
    if (*top < 0) MERR(CALC_ERR_SYNTAX, "Syntax error");
    double a = stack[*top];
    switch (type) {
    case MATH_OP_NEG: stack[*top] = -a; break;
    case MATH_OP_FACT:
        if (!is_count(a, CALC_RESULT_MAX)) MERR(CALC_ERR_DOMAIN, "Domain error: n!");
        if (a > 69.0) MERR(CALC_ERR_RESULT_OVERFLOW, "Overflow");   /* 70! >= 1E100 */
        stack[*top] = calc_factorial((int)a);
        break;
    /* Angle-override postfix operators (guidebook p. 2-3/2-5).
     * Normalise the value so trig functions (which multiply by deg_factor) see
     * the correct result regardless of the current angle mode:
     *   °  in RAD mode: convert degrees→radians (x * π/180)
     *   °  in DEG mode: no-op (value is already in degrees)
     *   r  in RAD mode: no-op (value is already in radians)
     *   r  in DEG mode: convert radians→degrees (x * 180/π) so trig's deg_factor cancels */
    case MATH_OP_DEGREE:
        stack[*top] = a * (CALC_PI_VALUE / 180.0) / deg_factor;
        break;
    case MATH_OP_RADIAN:
        stack[*top] = a / deg_factor;
        break;
    case MATH_FUNC_SIN:
    case MATH_FUNC_COS:
    case MATH_FUNC_TAN:
        if (!eval_trig(type, a * deg_factor, &stack[*top])) MERR(CALC_ERR_DOMAIN, "Domain error: tan");
        break;
    case MATH_FUNC_ASIN:
        if (a < -1.0 || a > 1.0) MERR(CALC_ERR_DOMAIN, "Domain error: asin");
        stack[*top] = asin(a) / deg_factor;
        break;
    case MATH_FUNC_ACOS:
        if (a < -1.0 || a > 1.0) MERR(CALC_ERR_DOMAIN, "Domain error: acos");
        stack[*top] = acos(a) / deg_factor;
        break;
    case MATH_FUNC_ATAN: stack[*top] = atan(a) / deg_factor; break;
    case MATH_FUNC_SINH: stack[*top] = sinh(a); break;
    case MATH_FUNC_COSH: stack[*top] = cosh(a); break;
    case MATH_FUNC_TANH: stack[*top] = tanh(a); break;
    case MATH_FUNC_ASINH: stack[*top] = asinh(a); break;
    case MATH_FUNC_ACOSH:
        if (a < 1.0) MERR(CALC_ERR_DOMAIN, "Domain error: acosh");
        stack[*top] = acosh(a);
        break;
    case MATH_FUNC_ATANH:
        if (a <= -1.0 || a >= 1.0) MERR(CALC_ERR_DOMAIN, "Domain error: atanh");
        stack[*top] = atanh(a);
        break;
    case MATH_FUNC_LN:
        if (a <= 0.0) MERR(CALC_ERR_DOMAIN, "Domain error: ln");
        stack[*top] = log(a);
        break;
    case MATH_FUNC_LOG:
        if (a <= 0.0) MERR(CALC_ERR_DOMAIN, "Domain error: log");
        stack[*top] = log10(a);
        break;
    case MATH_FUNC_CBRT: stack[*top] = cbrt(a); break;
    case MATH_FUNC_SQRT:
        if (a < 0.0) MERR(CALC_ERR_IMAGINARY, "Imaginary result");   /* ERROR 03 */
        stack[*top] = sqrt(a);
        break;
    case MATH_FUNC_ABS: stack[*top] = fabs(a); break;
    case MATH_FUNC_EXP: stack[*top] = exp(a); break;
    case MATH_FUNC_IPART: stack[*top] = trunc(a); break;
    case MATH_FUNC_FPART: stack[*top] = a - trunc(a); break;
    case MATH_FUNC_INT: stack[*top] = floor(a); break;
    case MATH_FUNC_LIST_X: {
        if (!ctx->stat_x || !ctx->stat_len) MERR(CALC_ERR_DOMAIN, "Domain error: {x}");
        int n = round_to_int(a);
        if (n < 1 || n > ctx->stat_len()) MERR(CALC_ERR_DOMAIN, "Domain error: {x}");
        stack[*top] = ctx->stat_x(n);
        break;
    }
    case MATH_FUNC_LIST_Y: {
        if (!ctx->stat_y || !ctx->stat_len) MERR(CALC_ERR_DOMAIN, "Domain error: {y}");
        int n = round_to_int(a);
        if (n < 1 || n > ctx->stat_len()) MERR(CALC_ERR_DOMAIN, "Domain error: {y}");
        stack[*top] = ctx->stat_y(n);
        break;
    }
    default: break;
    }
#undef MERR
    is_matrix[*top] = false;
    return true;
}

/* Comparison operators: =, ≠, >, ≥, <, ≤ — always return 0.0 or 1.0. */
static bool eval_comparison(MathTokenType_t type,
                            double *stack, bool *is_matrix, int *top,
                            CalcResult_t *res)
{
    if (*top < 1) {
        CalcEval_SetError(res, CALC_ERR_SYNTAX, "Syntax error");
        return false;
    }
    /* Compare at the TI-81's 13 stored digits, so .1+.2=.3 is true as on the
     * original, not false as raw binary doubles would say. */
    double b = round_to_stored_digits(stack[(*top)--]);
    double a = round_to_stored_digits(stack[*top]);
    switch (type) {
    case MATH_OP_EQ: stack[*top] = (a == b) ? 1.0 : 0.0; break;
    case MATH_OP_NEQ: stack[*top] = (a != b) ? 1.0 : 0.0; break;
    case MATH_OP_GT: stack[*top] = (a > b) ? 1.0 : 0.0; break;
    case MATH_OP_GTE: stack[*top] = (a >= b) ? 1.0 : 0.0; break;
    case MATH_OP_LT: stack[*top] = (a < b) ? 1.0 : 0.0; break;
    case MATH_OP_LTE: stack[*top] = (a <= b) ? 1.0 : 0.0; break;
    default: break;
    }
    is_matrix[*top] = false;
    return true;
}

/* Scalar binary arithmetic: +, -, *, /, ^, nPr, nCr. */
static bool eval_binary_op(MathTokenType_t type,
                           double *stack, bool *is_matrix, int *top,
                           CalcResult_t *res)
{
#define MERR(code, msg)                        \
    do {                                       \
        CalcEval_SetError(res, (code), (msg)); \
        return false;                          \
    } while (0)
    if (*top < 1) MERR(CALC_ERR_SYNTAX, "Syntax error");
    double b = stack[(*top)--];
    double a = stack[*top];
    switch (type) {
    case MATH_OP_ADD: stack[*top] = a + b; break;
    case MATH_OP_SUB: stack[*top] = a - b; break;
    case MATH_OP_MUL: stack[*top] = a * b; break;
    case MATH_OP_DIV:
        if (b == 0.0) MERR(CALC_ERR_DIV_ZERO, "Division by zero");
        stack[*top] = a / b;
        break;
    case MATH_OP_POW:
        /* A negative base needs an integer exponent: (-8)^.5 is a root with an
         * imaginary result, ERROR 03 */
        if (a < 0.0 && b != floor(b)) MERR(CALC_ERR_IMAGINARY, "Imaginary result");
        if (a == 0.0 && b < 0.0) MERR(CALC_ERR_DIV_ZERO, "Division by zero");   /* 0^-1 */
        stack[*top] = pow(a, b);
        break;
    case MATH_OP_NPR: {
        if (!is_count(a, 1e9) || !is_count(b, 1e9)) MERR(CALC_ERR_DOMAIN, "Domain error: nPr");
        double v = calc_npr((int)a, (int)b);
        if (isnan(v)) MERR(CALC_ERR_DOMAIN, "Domain error: nPr");
        stack[*top] = v;
        break;
    }
    case MATH_OP_NCR: {
        if (!is_count(a, 1e9) || !is_count(b, 1e9)) MERR(CALC_ERR_DOMAIN, "Domain error: nCr");
        double v = calc_ncr((int)a, (int)b);
        if (isnan(v)) MERR(CALC_ERR_DOMAIN, "Domain error: nCr");
        stack[*top] = v;
        break;
    }
    default: break;
    }
#undef MERR
    is_matrix[*top] = false;
    return true;
}

/*---------------------------------------------------------------------------
 * Stage 3 — RPN evaluator helpers
 *--------------------------------------------------------------------------*/

/* The value of the equation a Y₁-Y₄ or X₁t-Y₃t reference names, at the same
 * X and T; an empty or missing one is 0. An equation may not refer to
 * another reference (guidebook ERROR 17), so one level is enough and one
 * workspace serves it: a nested reference is 0. False on an error, in *res. */
static bool eval_equation_ref(CalcContext_t *ctx, const char *text, bool param,
                              double x_val, double t_val, double *value, CalcResult_t *res)
{
    *value = 0.0;
    if (text == NULL || text[0] == '\0' || ctx->y_depth != 0) return true;
    ctx->y_depth++;
    CalcResult_t r;
    CalcError_t  perr = Calc_Parse(ctx, text, param, &ctx->work[1]);
    if (perr == CALC_OK) {
        r = Calc_Eval(ctx, &ctx->work[1], x_val, t_val);
    } else {
        r = (CalcResult_t){0.0, CALC_OK, "", false, 0, 0};
        CalcEval_SetError(&r, perr, "Syntax error");
    }
    ctx->y_depth--;
    if (r.error != CALC_OK) {
        *res = r;
        return false;
    }
    *value = r.value;
    return true;
}

/* 1=pushed (caller should continue), 0=not a push operand (fall through to dispatch), -1=error. */
static int rpn_eval_push(CalcContext_t *ctx, const MathToken_t *tok,
                         double x_val, double t_val,
                         double *stack, bool *is_matrix, int *top, CalcResult_t *res)
{
    MathTokenType_t tt = tok->type;
    if (tt == MATH_NUMBER)
        return rpn_push(stack, is_matrix, top, tok->value, false, res) ? 1 : -1;
    if (tt == MATH_VAR_X)
        return rpn_push(stack, is_matrix, top, x_val, false, res) ? 1 : -1;
    if (tt == MATH_VAR_T)
        return rpn_push(stack, is_matrix, top, t_val, false, res) ? 1 : -1;
    if (tt >= MATH_VAR_Y1 && tt <= MATH_VAR_Y3T) {
        const char *text  = NULL;
        bool        param = tt >= MATH_VAR_X1T;
        if (!param) {
            uint8_t idx = (uint8_t)(tt - MATH_VAR_Y1);
            if (ctx->y_equations != NULL && idx < ctx->y_count) text = ctx->y_equations[idx];
        } else {
            uint8_t idx = (uint8_t)(tt - MATH_VAR_X1T), pair = (uint8_t)(idx / 2);
            const char (*side)[64] = (idx % 2) ? ctx->param_y : ctx->param_x;
            if (side != NULL && pair < ctx->param_count) text = side[pair];
        }
        double y_val = 0.0;
        if (!eval_equation_ref(ctx, text, param, x_val, t_val, &y_val, res)) return -1;
        return rpn_push(stack, is_matrix, top, y_val, false, res) ? 1 : -1;
    }
    if (tt == MATH_MATRIX_VAL)
        return rpn_push(stack, is_matrix, top, tok->value, true, res) ? 1 : -1;
    return 0;
}

/* 1=handled (caller should continue), 0=not a special op (fall through), -1=error.
 * Covers R>P / P>R (coordinate conversion with variable side-effects) and nDeriv;
 * gives Round( with one argument its missing one. */
static int rpn_eval_special(CalcContext_t *ctx, MathToken_t tok, double x_val,
                            double *stack, bool *is_matrix, int *top,
                            const GraphEquation_t *nderiv_eq, CalcResult_t *res)
{
    MathTokenType_t tt = tok.type;
    if (tt == MATH_FUNC_ROUND && tok.value == 1.0) {
        /* Round(x): no places given; eval_mat_round reads NaN as ten digits */
        if (!rpn_push(stack, is_matrix, top, (double)NAN, false, res)) return -1;
        return 0;   /* then Round( itself, as eval_operator does it */
    }
    if (tt == MATH_FUNC_R_TO_P || tt == MATH_FUNC_P_TO_R) {
        if (*top < 1) {
            CalcEval_SetError(res, CALC_ERR_SYNTAX, "Syntax error");
            return -1;
        }
        double b = stack[(*top)--];
        double a = stack[*top];
        if (tt == MATH_FUNC_R_TO_P) {
            double r     = sqrt(a * a + b * b);
            double theta = atan2(b, a);
            if (ctx->degrees) theta *= (180.0 / CALC_PI_VALUE); /* degrees ↔ radians */
            ctx->vars['R' - 'A'] = r;
            ctx->vars[26]        = theta;
            stack[*top]          = r;
        } else {
            double theta_rad = ctx->degrees ? b * (CALC_PI_VALUE / 180.0) : b;
            double c, s;   /* exact at multiples of 90°: P▶R(1,π) is (-1,0) (p. 2-4) */
            eval_trig(MATH_FUNC_COS, theta_rad, &c);
            eval_trig(MATH_FUNC_SIN, theta_rad, &s);
            double x             = a * c;
            double y             = a * s;
            ctx->vars['X' - 'A'] = x;
            ctx->vars['Y' - 'A'] = y;
            stack[*top]          = x;
        }
        is_matrix[*top] = false;
        return 1;
    }
    if (tt == MATH_FUNC_NDERIV) {
        /* tok.value 2: NDeriv(expr,ΔX), the guidebook's (p. 2-4): stack [ΔX],
         * at the current X. The old nDeriv(expr,X,val[,dx]): 0, stack
         * [X_ref, val], ΔX 1E-3; 1, stack [X_ref, val, dx]. */
        bool guidebook   = (tok.value == 2.0);
        bool has_eps_arg = (tok.value != 0.0);
        int  min_stack   = guidebook ? 0 : has_eps_arg ? 2
                                                       : 1;
        if (*top < min_stack) {
            CalcEval_SetError(res, CALC_ERR_SYNTAX, "Syntax error");
            return -1;
        }
        double eps = 1e-3;
        double val = x_val;
        if (guidebook) {
            if (is_matrix[*top]) {
                CalcEval_SetError(res, CALC_ERR_MATRIX_OP, "Matrix error");
                return -1;
            }
            eps = stack[(*top)--];
            if (eps == 0.0) {
                CalcEval_SetError(res, CALC_ERR_DIV_ZERO, "Divide by 0");
                return -1;
            }
        } else {
            if (has_eps_arg) {
                eps = stack[(*top)--];
                if (eps <= 0.0 || !isfinite(eps)) eps = 1e-3;
            }
            val = stack[(*top)--];
            (*top)--; /* discard X_ref */
        }
        const TokenList_t *f  = (const TokenList_t *)nderiv_eq;
        CalcResult_t       fp = CalcEval_Rpn(ctx, f, val + eps, 0.0, NULL);
        if (fp.error != CALC_OK) {
            *res = fp;
            return -1;
        }
        CalcResult_t fm = CalcEval_Rpn(ctx, f, val - eps, 0.0, NULL);
        if (fm.error != CALC_OK) {
            *res = fm;
            return -1;
        }
        double deriv = (fp.value - fm.value) / (2.0 * eps);
        return rpn_push(stack, is_matrix, top, deriv, false, res) ? 1 : -1;
    }
    return 0;
}

/*---------------------------------------------------------------------------
 * Stage 3 — RPN evaluator
 *--------------------------------------------------------------------------*/

/* Apply one operator or function token to the stack. */
static bool eval_operator(CalcContext_t *ctx, MathTokenType_t tt, double *stack, bool *is_matrix, int *top,
                          double deg_factor, CalcResult_t *res)
{
    /* Route ADD/SUB/MUL to matrix handler when either operand is a matrix */
    bool mat_arith = (tt == MATH_OP_ADD || tt == MATH_OP_SUB || tt == MATH_OP_MUL) && *top >= 1 && (is_matrix[*top] || is_matrix[*top - 1]);
    /* Route NEG to matrix handler when the operand is a matrix */
    bool mat_neg = (tt == MATH_OP_NEG) && *top >= 0 && is_matrix[*top];
    /* Route POW to matrix handler when the base (below exponent) is a matrix */
    bool mat_pow = (tt == MATH_OP_POW) && *top >= 1 && is_matrix[*top - 1];

    bool ok;
    if (tt == MATH_OP_TRANSPOSE || tt == MATH_FUNC_DET ||
        tt == MATH_FUNC_ROWSWAP || tt == MATH_FUNC_ROWPLUS ||
        tt == MATH_FUNC_MROW || tt == MATH_FUNC_MROWPLUS ||
        tt == MATH_FUNC_ROUND || mat_arith) {
        ok = eval_matrix_func(ctx->matrices, tt, stack, is_matrix, top, res);
    } else if (mat_neg) {
        ok = eval_mat_negate(ctx->matrices, stack, is_matrix, top, res);
    } else if (mat_pow) {
        ok = eval_mat_pow(ctx->matrices, stack, is_matrix, top, res);
    } else if (tt == MATH_OP_NEG || tt == MATH_OP_FACT ||
               tt == MATH_OP_DEGREE || tt == MATH_OP_RADIAN ||
               is_function(tt)) {
        ok = eval_unary_func(ctx, tt, stack, is_matrix, top, deg_factor, res);
    } else if (tt == MATH_OP_EQ || tt == MATH_OP_NEQ || tt == MATH_OP_GT ||
               tt == MATH_OP_GTE || tt == MATH_OP_LT || tt == MATH_OP_LTE) {
        ok = eval_comparison(tt, stack, is_matrix, top, res);
    } else {
        ok = eval_binary_op(tt, stack, is_matrix, top, res);
    }
    return ok;
}

CalcResult_t CalcEval_Rpn(CalcContext_t *ctx, const TokenList_t *rpn,
                          double x_val, double t_val, const GraphEquation_t *nderiv_eq)
{
    CalcResult_t res = {0.0, CALC_OK, "", false, 0, 0};

    double stack[CALC_MAX_STACK];
    bool   is_matrix[CALC_MAX_STACK];
    int    top = -1;

    double deg_factor = ctx->degrees ? (CALC_PI_VALUE / 180.0) : 1.0;

    for (int i = 0; i < rpn->count; i++) {
        MathToken_t     tok = rpn->tokens[i];
        MathTokenType_t tt  = tok.type;

        int r = rpn_eval_push(ctx, &tok, x_val, t_val, stack, is_matrix, &top, &res);
        if (r < 0) return res;
        if (r == 0) {
            r = rpn_eval_special(ctx, tok, x_val, stack, is_matrix, &top, nderiv_eq, &res);
            if (r < 0) return res;
        }
        if (r == 0 && !eval_operator(ctx, tt, stack, is_matrix, &top, deg_factor, &res)) return res;

        /* Every intermediate result must stay in range, as on the TI-81. */
        if (top >= 0 && !is_matrix[top] && !rpn_check_range(&stack[top], &res)) return res;
    }

    if (top != 0) {
        res.error = CALC_ERR_SYNTAX;
        strncpy(res.error_msg, "Syntax error", sizeof(res.error_msg) - 1);
        return res;
    }

    if (is_matrix[0]) {
        res.has_matrix = true;
        res.matrix_idx = (uint8_t)round_to_int(stack[0]);
    } else {
        res.value = stack[0];
    }
    return res;
}
