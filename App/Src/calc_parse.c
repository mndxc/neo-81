/**
 * @file    calc_parse.c
 * @brief   The maths engine, stage 1: an expression string to postfix tokens.
 *          tokenize() splits it, implicit_mul_pass() inserts the multiplication
 *          the TI-81 implies ("2X", "3(4)"), shunting_yard() orders it by the
 *          TI-81 order of evaluation (guidebook p. 1-12).
 */

#include "calc_engine_internal.h"
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <ctype.h>

/*---------------------------------------------------------------------------
 * Stage 1 — Tokenizer helpers
 *--------------------------------------------------------------------------*/

/* Append a token of @p len source bytes at *p, and advance past them. */
static CalcError_t emit(TokenList_t *out, const char **p, size_t len,
                        MathTokenType_t type, double value, bool *matched)
{
    if (out->count >= CALC_MAX_TOKENS) return CALC_ERR_OVERFLOW;
    out->tokens[out->count].type  = type;
    out->tokens[out->count].value = value;
    out->count++;
    *p += len;
    *matched = true;
    return CALC_OK;
}

/* Bytes in the number literal at s (0 if none), its value in *val: digits
 * with at most one '.', then optionally the E of [EE], a negation sign and the
 * exponent's digits (guidebook p. 1-17). "E3" alone is 1E3. Only these
 * characters: a letter E is the variable E, and "0X" is 0 times X. */
static size_t scan_number(const char *s, double *val)
{
    size_t i = 0, digits = 0;
    bool   dot = false;
    for (; isdigit((unsigned char)s[i]) || (s[i] == '.' && !dot); i++) {
        dot |= s[i] == '.';
        digits += s[i] != '.';
    }
    if (digits == 0 && i != 0) return 0;   /* a lone '.' */
    size_t mant = i, exp_at = 0, exp_len = 0;
    bool   exp_neg = false;
    size_t ee      = strlen(CALC_SYM_EE);
    if (strncmp(s + i, CALC_SYM_EE, ee) == 0) {
        exp_at     = i + ee;
        size_t neg = strncmp(s + exp_at, CALC_SYM_NEG, strlen(CALC_SYM_NEG)) == 0 ? strlen(CALC_SYM_NEG) : 0;
        size_t d   = exp_at + neg;
        size_t k   = d;
        while (isdigit((unsigned char)s[k]))
            k++;
        if (k == d) return 0;   /* no exponent: not a number */
        exp_neg = neg != 0;
        exp_at  = d;
        exp_len = k - d;
        i       = k;
    } else if (digits == 0) {
        return 0;
    }
    char text[CALC_EXPR_MAX_LEN];
    if (mant + exp_len + 4 > sizeof(text)) return 0;   /* "1" for "E3", 'e', '-', NUL */
    size_t n = 0;
    if (digits == 0) text[n++] = '1';   /* "E3" is 1E3 */
    memcpy(text + n, s, mant);
    n += mant;
    if (exp_len) {
        text[n++] = 'e';
        if (exp_neg) text[n++] = '-';
        memcpy(text + n, s + exp_at, exp_len);
        n += exp_len;
    }
    text[n] = '\0';
    *val    = strtod(text, NULL);
    return i;
}

/* A number literal at *p: the 10 of [10^x], plain, or after '^' with its sign folded in, so
 * shunting-yard never tries to pop '^' before its right operand is ready
 * (2^⁻3 → tokens [2, ^, -3] rather than [2, ^, NEG, 3]). *matched is false
 * if *p is not a number. */
static CalcError_t try_tokenize_number(const char **p, TokenList_t *out, bool *matched)
{
    *matched = false;
    if (strncmp(*p, CALC_SYM_TEN, strlen(CALC_SYM_TEN)) == 0)
        return emit(out, p, strlen(CALC_SYM_TEN), MATH_NUMBER, 10.0, matched);
    size_t neg = (strncmp(*p, CALC_SYM_NEG, strlen(CALC_SYM_NEG)) == 0 && out->count > 0 &&
                  out->tokens[out->count - 1].type == MATH_OP_POW)
                     ? strlen(CALC_SYM_NEG)
                     : 0;
    double val;
    size_t n = scan_number(*p + neg, &val);
    if (n == 0) return CALC_OK;
    return emit(out, p, n + neg, MATH_NUMBER, neg ? -val : val, matched);
}

/* The first ',' or ')' at nesting depth 0 from @p s (or its end); counts the
 * depth-0 commas up to the closing ')' in @p commas when it is not NULL. */
static const char *scan_top_level(const char *s, bool stop_at_comma, int *commas)
{
    int depth = 0;
    for (; *s != '\0'; s++) {
        if (*s == '(') depth++;
        else if (*s == ')' && depth-- == 0) break;
        else if (*s == ',' && depth == 0) {
            if (stop_at_comma) break;
            if (commas) (*commas)++;
        }
    }
    return s;
}

/* [A], [B], [C] or a matrix Ans, @p slot, its name 3 bytes long; [A](r,c)
 * and Ans(r,c) with number subscripts read one element (1-based, guidebook
 * p. 6-10). Other subscripts are left to the store syntax. */
static CalcError_t tokenize_matrix_ref(const CalcContext_t *ctx, int slot, const char **p,
                                       TokenList_t *out, bool *matched)
{
    const char *after = *p + 3;
    if (*after == '(') {
        char *end1, *end2;
        long  row = strtol(after + 1, &end1, 10);
        if (end1 != after + 1 && *end1 == ',') {
            long col = strtol(end1 + 1, &end2, 10);
            if (end2 != end1 + 1 && *end2 == ')') {
                const CalcMatrix_t *m = &ctx->matrices[slot];
                if (row < 1 || row > m->rows || col < 1 || col > m->cols)
                    return CALC_ERR_INVALID;
                return emit(out, p, (size_t)(end2 + 1 - *p), MATH_NUMBER,
                            m->data[row - 1][col - 1], matched);
            }
        }
    }
    return emit(out, p, 3, MATH_MATRIX_VAL, (double)slot, matched);
}

/* NDeriv(expr,ΔX) (p. 2-4): the expression is compiled on its own into
 * @p nderiv_out, to be evaluated at X±ΔX later, X its current value; the
 * token stream gets MATH_FUNC_NDERIV (value 2) and '(' and continues at ΔX.
 * nDeriv(expr,X,val[,dx]), in programs saved before 2026-12-07, continues at
 * X instead, so the shunting-yard sees X and val (and dx) as its operands;
 * its value is 1 when dx is given, 0 when not. */
static CalcError_t tokenize_nderiv(const CalcContext_t *ctx, const char **p,
                                   TokenList_t *out, GraphEquation_t *nderiv_out,
                                   bool *matched)
{
    const char *arg1  = *p + 7;
    const char *comma = scan_top_level(arg1, true, NULL);
    if (*comma != ',') return CALC_ERR_SYNTAX;
    size_t len = (size_t)(comma - arg1);
    if (len == 0 || len >= CALC_EXPR_MAX_LEN) return CALC_ERR_SYNTAX;
    if (nderiv_out == NULL) return CALC_ERR_OVERFLOW;   /* nDeriv inside nDeriv: ERROR 07 */

    char expr[CALC_EXPR_MAX_LEN];
    memcpy(expr, arg1, len);
    expr[len]       = '\0';
    CalcError_t err = CalcParse_ToPostfix(ctx, expr, false, nderiv_out, NULL, NULL);
    if (err != CALC_OK) return err;

    int commas = 0;
    scan_top_level(comma + 1, false, &commas);
    if (out->count + 2 > CALC_MAX_TOKENS) return CALC_ERR_OVERFLOW;
    const char *rest = comma + 1;
    double      form = commas >= 2 ? 1.0 : 0.0;
    if (**p == 'N') {
        if (commas != 0) return CALC_ERR_SYNTAX;   /* two arguments */
        form = 2.0;
    }
    emit(out, p, 0, MATH_FUNC_NDERIV, form, matched);
    emit(out, p, 0, MATH_PAREN_LEFT, 0.0, matched);
    *p = rest;
    return CALC_OK;
}

/* Named functions and keyword operators. A name that starts another must
 * come first ("sinh" before "sin"). '(' is not part of a name: it is its own
 * token, which the shunting-yard needs. */
static const struct {
    const char     *name;
    MathTokenType_t type;
} k_functions[] = {
    {CALC_SYM_R_TO_P, MATH_FUNC_R_TO_P},
    {CALC_SYM_P_TO_R, MATH_FUNC_P_TO_R},
    {"sin" CALC_SYM_INV, MATH_FUNC_ASIN},  /* sin⁻¹ (2nd SIN), before sin */
    {"cos" CALC_SYM_INV, MATH_FUNC_ACOS},
    {"tan" CALC_SYM_INV, MATH_FUNC_ATAN},
    {"sinh" CALC_SYM_INV, MATH_FUNC_ASINH},   /* before sinh */
    {"cosh" CALC_SYM_INV, MATH_FUNC_ACOSH},
    {"tanh" CALC_SYM_INV, MATH_FUNC_ATANH},
    {"asinh", MATH_FUNC_ASINH},
    {"acosh", MATH_FUNC_ACOSH},
    {"atanh", MATH_FUNC_ATANH},
    {"sinh", MATH_FUNC_SINH},
    {"cosh", MATH_FUNC_COSH},
    {"tanh", MATH_FUNC_TANH},
    {"sin", MATH_FUNC_SIN},
    {"cos", MATH_FUNC_COS},
    {"tan", MATH_FUNC_TAN},
    {"asin", MATH_FUNC_ASIN},
    {"acos", MATH_FUNC_ACOS},
    {"atan", MATH_FUNC_ATAN},
    {"ln", MATH_FUNC_LN},
    {"log", MATH_FUNC_LOG},
    {"\xE2\x88\x9A", MATH_FUNC_SQRT},              /* √ */
    {CALC_SYM_CBRT, MATH_FUNC_CBRT},
    {"abs", MATH_FUNC_ABS},
    {"exp", MATH_FUNC_EXP},
    {"Round", MATH_FUNC_ROUND},
    {"round", MATH_FUNC_ROUND},   /* lower-case names: saved before 2026-12-06 */
    {"IPart", MATH_FUNC_IPART},
    {"FPart", MATH_FUNC_FPART},
    {"Int", MATH_FUNC_INT},
    {"iPart", MATH_FUNC_IPART},   /* lower-case names: saved before 2026-12-07 */
    {"fPart", MATH_FUNC_FPART},
    {"int", MATH_FUNC_INT},
    {"nPr", MATH_OP_NPR},
    {"nCr", MATH_OP_NCR},
    {"*Row+", MATH_FUNC_MROWPLUS},
    {"*Row", MATH_FUNC_MROW},
    {"RowSwap", MATH_FUNC_ROWSWAP},
    {"Row+", MATH_FUNC_ROWPLUS},
    {"*row+", MATH_FUNC_MROWPLUS},
    {"*row", MATH_FUNC_MROW},
    {"rowSwap", MATH_FUNC_ROWSWAP},
    {"row+", MATH_FUNC_ROWPLUS},
    {"det", MATH_FUNC_DET},
    {"{x}", MATH_FUNC_LIST_X},   /* {x}(n): a stat data point, 1-based */
    {"{y}", MATH_FUNC_LIST_Y},
};

static bool at_utf8(const char *p, unsigned char b0, unsigned char b1)
{
    return (unsigned char)p[0] == b0 && (unsigned char)p[1] == b1;
}

/* The statistics variables' symbols, in CalcStatVar_t order. n, a, b, r and
 * the ² of Σx² and Σy² are private-use characters drawn as those letters
 * (calc_engine.h): r alone is the radian mark, and a, b then sin would read
 * as abs. */
#define STAT_SQ "\xEE\x80\x8A"   /* ² */
static const char *const k_stat_names[CALC_STAT_VAR_COUNT] = {
    "\xEE\x80\x86",           /* n */
    "\xEE\x80\x80",           /* x̄ */
    "Sx",
    "\xCF\x83x",               /* σx */
    "\xC8\xB3",                /* ȳ */
    "Sy",
    "\xCF\x83y",               /* σy */
    "\xCE\xA3x",               /* Σx */
    "\xCE\xA3x" STAT_SQ,       /* Σx² */
    "\xCE\xA3y",               /* Σy */
    "\xCE\xA3y" STAT_SQ,       /* Σy² */
    "\xCE\xA3xy",              /* Σxy */
    "\xEE\x80\x87",           /* a */
    "\xEE\x80\x88",           /* b */
    "\xEE\x80\x89",           /* r */
};

const char *Calc_StatVarName(CalcStatVar_t v)
{
    return (unsigned)v < CALC_STAT_VAR_COUNT ? k_stat_names[v] : "";
}

static const char *const k_sys_names[CALC_SYS_VAR_COUNT] = {
    "Arow",
    "Acol",
    "Brow",
    "Bcol",
    "Crow",
    "Ccol",
    "Dim{x}",
    "Xmin",
    "Xmax",
    "Xscl",
    "Ymin",
    "Ymax",
    "Yscl",
    "Xres",
    "Tmin",
    "Tmax",
    "Tstep",
};

const char *Calc_SysVarName(CalcSysVar_t v)
{
    return (unsigned)v < CALC_SYS_VAR_COUNT ? k_sys_names[v] : "";
}

/* The longest of @p names that starts at @p p (Σx² before Σx), and its
 * length in *len; -1 if none does. */
static int longest_name(const char *p, const char *const *names, int count, size_t *len)
{
    int found = -1;
    *len      = 0;
    for (int i = 0; i < count; i++) {
        size_t n = strlen(names[i]);
        if (n > *len && strncmp(p, names[i], n) == 0) found = i, *len = n;
    }
    return found;
}

/* A VARS variable at *p, read now: a statistics variable, ERROR 08 if it has
 * not been calculated (p. 7-11); a matrix dimension (p. 6-11); Dim{x} or a
 * RANGE variable (p. 3-17). "Arow" is the dimension, not A then row+(: the
 * longer name wins, as with the other names. */
static CalcError_t try_vars_var(const CalcContext_t *ctx, const char **p, TokenList_t *out,
                                bool *matched)
{
    size_t len;
    double v;
    int    i = longest_name(*p, k_stat_names, CALC_STAT_VAR_COUNT, &len);
    if (i >= 0) {
        if (ctx->stat_var == NULL || !ctx->stat_var((CalcStatVar_t)i, &v)) return CALC_ERR_UNDEFINED;
        return emit(out, p, len, MATH_NUMBER, v, matched);
    }
    i = longest_name(*p, k_sys_names, CALC_SYS_VAR_COUNT, &len);
    if (i < 0) return CALC_OK;
    if (i < CALC_DIM_X) {
        const CalcMatrix_t *m = &ctx->matrices[i / 2];
        v                     = (i % 2 == 0) ? m->rows : m->cols;
    } else if (ctx->sys_get == NULL || !ctx->sys_get((CalcSysVar_t)i, &v)) {
        return CALC_ERR_UNDEFINED;
    }
    return emit(out, p, len, MATH_NUMBER, v, matched);
}

/* Try to tokenize a name at *p: the VARS variables, Ans, X, T, [A]-[C], π, rand, nDeriv(, the
 * named functions, e, the radian mark r, Y₁-Y₄, X₁t-Y₃t, A-Z and θ. The order of the
 * checks matters where one name starts another; each says why it is where
 * it is. *matched is false if *p is not a name. */
static CalcError_t try_tokenize_identifier(const CalcContext_t *ctx,
                                           const char **p, TokenList_t *out,
                                           bool             param_mode,
                                           GraphEquation_t *nderiv_out,
                                           bool            *matched)
{
    const char *s = *p;
    *matched      = false;

    CalcError_t err = try_vars_var(ctx, p, out, matched);   /* before X, T and the letters */
    if (err != CALC_OK || *matched) return err;
    if (strncmp(s, CALC_SYM_ANS, 3) == 0)
        return ctx->ans_is_matrix ? tokenize_matrix_ref(ctx, CALC_MATRIX_ANS, p, out, matched)
                                  : emit(out, p, 3, MATH_NUMBER, ctx->ans, matched);
    /* X₁t-Y₃t: "X"/"Y" + U+2081..U+2083 (E2 82 81..83) + "t", before X and Y₁ */
    if ((s[0] == 'X' || s[0] == 'Y') && at_utf8(s + 1, 0xE2, 0x82) &&
        (unsigned char)s[3] >= 0x81u && (unsigned char)s[3] <= 0x83u && s[4] == 't') {
        int idx = 2 * ((unsigned char)s[3] - 0x81) + (s[0] == 'Y');
        return emit(out, p, 5, (MathTokenType_t)(MATH_VAR_X1T + idx), (double)idx, matched);
    }
    if (*s == 'x' || *s == 'X')      /* its value comes at evaluation */
        return emit(out, p, 1, MATH_VAR_X, 0.0, matched);
    /* before A-Z, so [A]'s letter is not the variable A */
    if (s[0] == '[' && s[1] >= 'A' && s[1] <= 'C' && s[2] == ']')
        return tokenize_matrix_ref(ctx, s[1] - 'A', p, out, matched);
    /* in parametric mode T is the free variable, not transpose or the variable T;
     * only the capital (X|T types it): a 't' starts tan and tanh */
    if (param_mode && *s == 'T')
        return emit(out, p, 1, MATH_VAR_T, 0.0, matched);
    /* T after a matrix or ')' transposes it; otherwise it is the variable T */
    if (*s == 'T' && out->count > 0) {
        MathTokenType_t prev = out->tokens[out->count - 1].type;
        if (prev == MATH_MATRIX_VAL || prev == MATH_PAREN_RIGHT)
            return emit(out, p, 1, MATH_OP_TRANSPOSE, 0.0, matched);
    }
    if (strncmp(s, "pi", 2) == 0 || at_utf8(s, 0xCF, 0x80))   /* "pi" or π: 2 bytes */
        return emit(out, p, 2, MATH_NUMBER, CALC_PI_VALUE, matched);
    /* Rand (p. 2-8), rand saved before 2026-12-07: a number between 0 and 1,
     * neither included, drawn now */
    if (strncmp(s, "Rand", 4) == 0 || strncmp(s, "rand", 4) == 0)
        return emit(out, p, 4, MATH_NUMBER, ((double)rand() + 1.0) / ((double)RAND_MAX + 2.0), matched);
    if (strncmp(s, "NDeriv(", 7) == 0 || strncmp(s, "nDeriv(", 7) == 0)
        return tokenize_nderiv(ctx, p, out, nderiv_out, matched);
    for (size_t i = 0; i < sizeof(k_functions) / sizeof(k_functions[0]); i++) {
        size_t len = strlen(k_functions[i].name);
        if (strncmp(s, k_functions[i].name, len) != 0) continue;
        double nargs = 0.0;   /* Round('s second argument is optional (p. 2-6) */
        if (k_functions[i].type == MATH_FUNC_ROUND && s[len] == '(') {
            int commas = 0;
            scan_top_level(s + len + 1, false, &commas);
            nargs = commas + 1;
        }
        return emit(out, p, len, k_functions[i].type, nargs, matched);
    }
    /* after the functions, so "exp", "rand" and "round" are taken first */
    if (*s == 'e') return emit(out, p, 1, MATH_NUMBER, 2.71828182845905, matched);
    if (*s == 'r') return emit(out, p, 1, MATH_OP_RADIAN, 0.0, matched);  /* p. 2-3 */
    /* Y₁-Y₄: "Y" + U+2081..U+2084 (E2 82 81..84), before the variable Y */
    if (s[0] == 'Y' && at_utf8(s + 1, 0xE2, 0x82) &&
        (unsigned char)s[3] >= 0x81u && (unsigned char)s[3] <= 0x84u) {
        int idx = (unsigned char)s[3] - 0x81;
        return emit(out, p, 4, (MathTokenType_t)(MATH_VAR_Y1 + idx), (double)idx, matched);
    }
    if (isupper((unsigned char)*s))   /* A-Z (X was taken above) */
        return emit(out, p, 1, MATH_NUMBER, ctx->vars[*s - 'A'], matched);
    if (at_utf8(s, 0xCE, 0xB8))       /* θ, stored after Z */
        return emit(out, p, 2, MATH_NUMBER, ctx->vars[26], matched);
    return CALC_OK;
}

/* True if a token of type @p t ends a value, so an operator may follow it:
 * anything but an operator, a function, a '(' or a ','. */
static bool ends_value(MathTokenType_t t)
{
    return !(is_operator(t) || is_function(t) || t == MATH_PAREN_LEFT || t == MATH_COMMA);
}

/* Try to tokenize an operator at *p.
 * Covers UTF-8 multi-byte comparison operators and single-character operators.
 * Returns CALC_OK with *matched==true on success, CALC_OK with *matched==false
 * if *p is not a known operator, or an error code on overflow. */
static CalcError_t try_tokenize_operator(const char **p, TokenList_t *out, bool *matched)
{
    *matched = false;

    /* [(-)] negates and [-] subtracts: a value can't follow the one, nor a
     * value be missing before the other (ERROR 06, guidebook p. 1-9) */
    bool after_value = out->count > 0 && ends_value(out->tokens[out->count - 1].type);
    if (strncmp(*p, CALC_SYM_NEG, strlen(CALC_SYM_NEG)) == 0) {
        if (after_value) return CALC_ERR_SYNTAX;
        return emit(out, p, strlen(CALC_SYM_NEG), MATH_OP_NEG, 0.0, matched);
    }
    if (**p == '-' && !after_value) return CALC_ERR_SYNTAX;

    /* Multi-byte UTF-8 operators first: the degree mark ° (p. 2-3), x² x³
     * x⁻¹ and ≠ ≥ ≤ */
    if (at_utf8(*p, 0xC2, 0xB0)) return emit(out, p, 2, MATH_OP_DEGREE, 0.0, matched);
    static const struct {
        const char *sym;
        double      power;
    } postfix_pow[] = {{CALC_SYM_SQUARE, 2.0}, {CALC_SYM_CUBE, 3.0}, {CALC_SYM_INV, -1.0}};
    for (size_t i = 0; i < sizeof(postfix_pow) / sizeof(postfix_pow[0]); i++) {
        size_t n = strlen(postfix_pow[i].sym);
        if (strncmp(*p, postfix_pow[i].sym, n) == 0)
            return emit(out, p, n, MATH_OP_POSTFIX_POW, postfix_pow[i].power, matched);
    }

    static const struct {
        const char     *seq;
        MathTokenType_t type;
    } cmp3[] = {
        {"\xE2\x89\xA0", MATH_OP_NEQ}, /* U+2260 ≠ */
        {"\xE2\x89\xA5", MATH_OP_GTE}, /* U+2265 ≥ */
        {"\xE2\x89\xA4", MATH_OP_LTE}, /* U+2264 ≤ */
    };
    for (int i = 0; i < 3; i++)
        if (strncmp(*p, cmp3[i].seq, 3) == 0) return emit(out, p, 3, cmp3[i].type, 0.0, matched);

    /* Single-character operators */
    MathTokenType_t op_type;
    switch (**p) {
    case '+': op_type = MATH_OP_ADD; break;
    case '=': op_type = MATH_OP_EQ; break;
    case '>': op_type = MATH_OP_GT; break;
    case '<': op_type = MATH_OP_LT; break;
    case '-': op_type = MATH_OP_SUB; break;
    case '*': op_type = MATH_OP_MUL; break;
    case '/': op_type = MATH_OP_DIV; break;
    case '^': op_type = MATH_OP_POW; break;
    case '!': op_type = MATH_OP_FACT; break;
    case '(': op_type = MATH_PAREN_LEFT; break;
    case ')': op_type = MATH_PAREN_RIGHT; break;
    case ',': op_type = MATH_COMMA; break;
    default:
        return CALC_OK; /* no match */
    }

    return emit(out, p, 1, op_type, 0.0, matched);
}

/*---------------------------------------------------------------------------
 * Stage 1 — Tokenizer
 *--------------------------------------------------------------------------*/

/* @p pos receives each token's first byte in @p expr, for errors. */
static CalcError_t tokenize(const CalcContext_t *ctx, const char *expr,
                            bool param_mode, TokenList_t *out,
                            GraphEquation_t *nderiv_out,
                            uint16_t *pos, uint16_t *err_offset_out)
{
    out->count    = 0;
    const char *p = expr;

    while (*p != '\0') {
        if (isspace((unsigned char)*p)) {
            p++;
            continue;
        }

        const char *start = p;
        uint8_t     first = out->count;
        bool        matched;
        CalcError_t err = try_tokenize_number(&p, out, &matched);
        if (err == CALC_OK && !matched)
            err = try_tokenize_identifier(ctx, &p, out, param_mode, nderiv_out, &matched);
        if (err == CALC_OK && !matched)
            err = try_tokenize_operator(&p, out, &matched);
        if (err == CALC_OK && !matched)
            err = CALC_ERR_SYNTAX; /* Unknown character */
        if (err != CALC_OK) {
            if (err_offset_out) *err_offset_out = (uint16_t)(p - expr);
            return err;
        }
        for (uint8_t i = first; i < out->count; i++)
            pos[i] = (uint16_t)(start - expr);
    }

    return CALC_OK;
}

/*---------------------------------------------------------------------------
 * Stage 1b — Implicit multiplication pass
 *
 * Inserts MATH_OP_MUL between adjacent tokens where implicit multiplication
 * is implied by juxtaposition.  Handled patterns:
 *   number·function    2sin(x)
 *   number·paren       2(3+4)
 *   paren·paren        (a+b)(c+d)
 *   number·number      2pi  (pi already resolved to a number token)
 *   paren·number       (x+1)2
 *
 * Rule: insert '*' when left token is NUMBER or ')' AND
 *       right token is NUMBER, '(', or any function.
 *---------------------------------------------------------------------------*/

/* Y₁-Y₄ and X₁t-Y₃t: a value, like a variable */
static bool is_equation_ref(MathTokenType_t tt)
{
    return tt >= MATH_VAR_Y1 && tt <= MATH_VAR_Y3T;
}

static CalcError_t implicit_mul_pass(TokenList_t *list, uint16_t *pos)
{
    for (int i = 0; i < (int)list->count - 1; i++) {
        MathTokenType_t cur  = list->tokens[i].type;
        MathTokenType_t next = list->tokens[i + 1].type;

        bool cur_is_y       = is_equation_ref(cur);
        bool next_is_y      = is_equation_ref(next);
        bool cur_is_value   = (cur == MATH_NUMBER || cur == MATH_VAR_X ||
                               cur == MATH_VAR_T || cur_is_y || cur == MATH_OP_POSTFIX_POW ||
                               cur == MATH_PAREN_RIGHT || cur == MATH_MATRIX_VAL);
        bool next_is_factor = (next == MATH_NUMBER || next == MATH_VAR_X ||
                               next == MATH_VAR_T || next_is_y ||
                               next == MATH_PAREN_LEFT ||
                               next == MATH_MATRIX_VAL || is_function(next));

        if (cur_is_value && next_is_factor) {
            if (list->count >= CALC_MAX_TOKENS)
                return CALC_ERR_OVERFLOW;
            /* Shift everything from i+1 onwards one position right */
            for (int j = (int)list->count; j > i + 1; j--) {
                list->tokens[j] = list->tokens[j - 1];
                pos[j]          = pos[j - 1];   /* the '*' takes its factor's place */
            }
            bool loose                = (next == MATH_PAREN_LEFT || is_function(next));
            list->tokens[i + 1].type  = loose ? MATH_OP_IMUL_LOOSE : MATH_OP_IMUL_TIGHT;
            list->tokens[i + 1].value = 0.0;
            list->count++;
            i++; /* skip the inserted '*' on the next iteration */
        }
    }
    return CALC_OK;
}

/*---------------------------------------------------------------------------
 * Stage 2 — Shunting-yard helpers
 *--------------------------------------------------------------------------*/

/* Append a token to the RPN output; implied multiplication becomes '*'. */
static CalcError_t sy_emit(TokenList_t *out, MathToken_t tok)
{
    if (out->count >= CALC_MAX_TOKENS) return CALC_ERR_OVERFLOW;
    if (tok.type == MATH_OP_IMUL_TIGHT || tok.type == MATH_OP_IMUL_LOOSE)
        tok.type = MATH_OP_MUL;
    out->tokens[out->count++] = tok;
    return CALC_OK;
}

static CalcError_t sy_push(const MathToken_t *tok, MathToken_t *op_stack, int *op_top)
{
    if (*op_top >= CALC_MAX_STACK - 1) return CALC_ERR_OVERFLOW;
    op_stack[++(*op_top)] = *tok;
    return CALC_OK;
}

/* An infix operator first moves to the output every stacked operator or
 * prefix function that binds as tight or tighter: every infix operator, ^
 * too, groups left to right (guidebook p. 1-8: 2^3^2 is 64).
 * A prefix operator has nothing to its left yet, so it is only pushed. */
static CalcError_t sy_handle_operator(const MathToken_t *tok,
                                      MathToken_t *op_stack, int *op_top,
                                      TokenList_t *out)
{
    if (!is_prefix(tok->type)) {
        int prec = precedence(tok->type);
        while (*op_top >= 0) {
            MathTokenType_t top = op_stack[*op_top].type;
            if (!is_operator(top) && !is_prefix(top)) break;   /* '(' or a call function */
            int top_prec = precedence(top);
            if (top_prec < prec) break;
            CalcError_t err = sy_emit(out, op_stack[(*op_top)--]);
            if (err != CALC_OK) return err;
        }
    }
    return sy_push(tok, op_stack, op_top);
}

/* Move stacked operators to the output down to the nearest '(' (not popped). */
static CalcError_t sy_pop_to_paren(MathToken_t *op_stack, int *op_top, TokenList_t *out)
{
    while (*op_top >= 0 && op_stack[*op_top].type != MATH_PAREN_LEFT) {
        CalcError_t err = sy_emit(out, op_stack[(*op_top)--]);
        if (err != CALC_OK) return err;
    }
    return CALC_OK;
}

/* Close a parenthesis: the '(' goes, and a call function that owned it is
 * complete. A prefix function before '(' stays: in "sin (2)^2" the
 * parentheses only group, and ^ still applies first (sin 4). */
static CalcError_t sy_close_paren(MathToken_t *op_stack, int *op_top, TokenList_t *out)
{
    CalcError_t err = sy_pop_to_paren(op_stack, op_top, out);
    if (err != CALC_OK) return err;
    if (*op_top < 0) return CALC_ERR_SYNTAX;   /* ')' without '(' */
    (*op_top)--;
    if (*op_top >= 0 && is_call_function(op_stack[*op_top].type))
        return sy_emit(out, op_stack[(*op_top)--]);
    return CALC_OK;
}

/* End of input: unmatched '(' close implicitly (guidebook p. 1-9: "You may
 * omit any right parenthesis at the end of an expression"). */
static CalcError_t sy_drain_stack(MathToken_t *op_stack, int *op_top,
                                  TokenList_t *out)
{
    while (*op_top >= 0) {
        CalcError_t err = (op_stack[*op_top].type == MATH_PAREN_LEFT)
                              ? sy_close_paren(op_stack, op_top, out)
                              : sy_emit(out, op_stack[(*op_top)--]);
        if (err != CALC_OK) return err;
    }
    return CALC_OK;
}

/*---------------------------------------------------------------------------
 * Stage 2 — Shunting-yard (infix -> postfix)
 *--------------------------------------------------------------------------*/

static CalcError_t shunting_yard(const TokenList_t *in, TokenList_t *out)
{
    MathToken_t op_stack[CALC_MAX_STACK];
    int         op_top = -1;
    out->count         = 0;

    for (int i = 0; i < in->count; i++) {
        MathToken_t     tok = in->tokens[i];
        MathTokenType_t tt  = tok.type;
        CalcError_t     err = CALC_OK;

        if (tt == MATH_NUMBER || tt == MATH_VAR_X || tt == MATH_VAR_T ||
            tt == MATH_MATRIX_VAL || is_equation_ref(tt) ||
            /* postfix operators apply at once to the value just output */
            tt == MATH_OP_FACT || tt == MATH_OP_TRANSPOSE ||
            tt == MATH_OP_DEGREE || tt == MATH_OP_RADIAN) {
            err = sy_emit(out, tok);
        } else if (tt == MATH_OP_POSTFIX_POW) {   /* x²: the power, then ^ */
            err = sy_emit(out, (MathToken_t){MATH_NUMBER, tok.value});
            if (err == CALC_OK) err = sy_emit(out, (MathToken_t){MATH_OP_POW, 0.0});
        } else if (is_call_function(tt) || tt == MATH_PAREN_LEFT) {
            err = sy_push(&tok, op_stack, &op_top);
        } else if (is_operator(tt) || is_prefix(tt)) {
            err = sy_handle_operator(&tok, op_stack, &op_top, out);
        } else if (tt == MATH_COMMA) {
            /* Argument separator: finish the current argument; the '(' stays */
            err = sy_pop_to_paren(op_stack, &op_top, out);
            if (err == CALC_OK && op_top < 0) err = CALC_ERR_SYNTAX;   /* comma outside a call */
        } else if (tt == MATH_PAREN_RIGHT) {
            err = sy_close_paren(op_stack, &op_top, out);
        }
        if (err != CALC_OK) return err;
    }

    return sy_drain_stack(op_stack, &op_top, out);
}

/*---------------------------------------------------------------------------
 * Stage 1c — Every operator has its operands
 *--------------------------------------------------------------------------*/

/* Walks the infix tokens expecting, in turn, an operand and then an
 * operator: an operator, ')' or ',' where an operand is needed, a ')' or
 * ',' outside parentheses, or an expression that stops while it needs one,
 * is a syntax error at that token's byte, or at @p end (guidebook p. 1-26:
 * the cursor goes "to the location where the error was detected"). Errors
 * the evaluator still finds (a call's argument count, a matrix where a
 * number goes) have no position. */
static CalcError_t check_operands(const TokenList_t *in, const uint16_t *pos, uint16_t end,
                                  uint16_t *err_offset)
{
    bool want  = true;   /* an operand comes next */
    int  depth = 0;
    for (uint8_t i = 0; i < in->count; i++) {
        MathTokenType_t tt = in->tokens[i].type;
        bool            ok;
        if (tt == MATH_PAREN_LEFT) {
            ok = want;
            depth++;
        } else if (is_prefix(tt) || is_call_function(tt)) {
            ok = want;   /* its argument comes next */
        } else if (is_operator(tt)) {
            ok   = !want;
            want = true;
        } else if (tt == MATH_PAREN_RIGHT || tt == MATH_COMMA) {
            ok   = !want && depth > 0;
            want = (tt == MATH_COMMA);
            if (tt == MATH_PAREN_RIGHT) depth--;
        } else if (tt == MATH_OP_FACT || tt == MATH_OP_TRANSPOSE || tt == MATH_OP_DEGREE ||
                   tt == MATH_OP_RADIAN || tt == MATH_OP_POSTFIX_POW) {
            ok = !want;   /* applies to the value before it */
        } else {
            ok   = want;  /* a value */
            want = false;
        }
        if (!ok) {
            if (err_offset) *err_offset = pos[i];
            return CALC_ERR_SYNTAX;
        }
    }
    if (want) {
        if (err_offset) *err_offset = end;
        return CALC_ERR_SYNTAX;
    }
    return CALC_OK;
}

/* tokenize, insert implied multiplication, check the operands and convert
 * to postfix: the whole parse, shared by every entry point. */
CalcError_t CalcParse_ToPostfix(const CalcContext_t *ctx, const char *expr,
                                bool param_mode, GraphEquation_t *out,
                                GraphEquation_t *nderiv_out, uint16_t *err_offset)
{
    out->count = 0;   /* a failed parse leaves nothing to evaluate */
    if (expr == NULL || expr[0] == '\0') return CALC_ERR_SYNTAX;
    TokenList_t infix = {.count = 0};
    uint16_t    pos[CALC_MAX_TOKENS];
    CalcError_t err = tokenize(ctx, expr, param_mode, &infix, nderiv_out, pos, err_offset);
    if (err == CALC_OK) err = implicit_mul_pass(&infix, pos);
    if (err == CALC_OK) err = check_operands(&infix, pos, (uint16_t)strlen(expr), err_offset);
    if (err == CALC_OK) err = shunting_yard(&infix, (TokenList_t *)out);
    return err;
}
