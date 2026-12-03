/**
 * @file    calc_engine.c
 * @brief   Calculator expression parser and evaluator.
 *
 * Processing pipeline:
 *   Tokenize() — string -> MathToken_t array (infix)
 *   ShuntingYard() — infix MathToken_t array -> postfix MathToken_t array
 *   EvaluateRPN() — postfix MathToken_t array -> double result
 */

#include "calc_engine.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <ctype.h>

/* Display and range rules (guidebook p. 1-15, B-3) */
#define CALC_DISPLAY_DIGITS  10      /* significant digits shown */
#define CALC_STORED_DIGITS   13      /* significant digits the TI-81 keeps; used for comparisons */
#define CALC_SCI_LO          1e-3    /* Normal mode: non-zero |values| below this show in Sci */
#define CALC_RESULT_MAX      1e100   /* |result| >= this is ERROR 01 OVERFLOW */
#define CALC_RESULT_MIN      1e-99   /* |result| below this underflows to 0 */
#define CALC_SINGULARITY_EPS 1e-10   /* pivot threshold below which matrix is singular */
#define CALC_PI_VALUE        3.14159265358979323846

/* User variable storage — A through Z, indexed by (ch - 'A'); [26] = θ */
double calc_variables[27] = {0};

/* Matrix storage — [A]=0, [B]=1, [C]=2, ANS=3 (result of last matrix op) */
CalcMatrix_t calc_matrices[CALC_MATRIX_COUNT] = {
    { .rows = 3, .cols = 3 },
    { .rows = 3, .cols = 3 },
    { .rows = 3, .cols = 3 },
    { .rows = 3, .cols = 3 },
};

/* Decimal display mode: 0=Float, 1=Fix0 … 10=Fix9 (mirrors MODE screen row 1) */
static uint8_t calc_decimal_mode = 0;
/* Notation mode: 0=Normal, 1=Sci, 2=Eng (mirrors MODE screen row 0) */
static uint8_t calc_notation_mode = 0;

/* Registered Y= equation strings — set via Calc_RegisterYEquations().
 * NULL until registered; Y₁–Y₄ tokens evaluate to 0.0 when NULL. */
static const char (*s_yeq)[64] = NULL;
static uint8_t s_yeq_count = 0;

/* Reentrancy guard — prevents infinite recursion when a Y= equation
 * references another Y= equation (or itself). */
static int s_y_eval_depth = 0;

/* Compiled postfix for the expression argument of nDeriv(expr, X, val).
 * Populated at tokenize time by the nDeriv( special case in try_tokenize_identifier(). */
static GraphEquation_t s_nderiv_eq = { .count = 0 };

/* Stat list accessors — registered via Calc_RegisterStatAccessors().
 * NULL until registered; {x}(n)/{y}(n) yield DOMAIN error when NULL. */
static double (*s_stat_get_x)(int n)   = NULL;
static double (*s_stat_get_y)(int n)   = NULL;
static int   (*s_stat_get_len)(void)  = NULL;

void Calc_SetDecimalMode(uint8_t mode) { calc_decimal_mode  = mode; }
uint8_t Calc_GetDecimalMode(void)      { return calc_decimal_mode;  }

void Calc_SetNotationMode(uint8_t mode) { calc_notation_mode  = mode; }
uint8_t Calc_GetNotationMode(void)      { return calc_notation_mode;  }

void Calc_RegisterYEquations(const char (*eqs)[64], uint8_t count)
{
    s_yeq       = eqs;
    s_yeq_count = count;
}

void Calc_RegisterStatAccessors(double (*get_x)(int n),
                                 double (*get_y)(int n),
                                 int   (*get_len)(void))
{
    s_stat_get_x   = get_x;
    s_stat_get_y   = get_y;
    s_stat_get_len = get_len;
}

/*---------------------------------------------------------------------------
 * Private types
 *--------------------------------------------------------------------------*/

typedef struct {
    MathToken_t tokens[CALC_MAX_TOKENS];
    uint8_t     count;
} TokenList_t;

/*---------------------------------------------------------------------------
 * Private helpers — operator properties
 *--------------------------------------------------------------------------*/

static bool is_operator(MathTokenType_t t)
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

static bool is_function(MathTokenType_t t)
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
static bool is_call_function(MathTokenType_t t)
{
    return (t == MATH_FUNC_ROUND   || t == MATH_FUNC_R_TO_P  || t == MATH_FUNC_P_TO_R ||
            t == MATH_FUNC_NDERIV  || t == MATH_FUNC_ROWSWAP || t == MATH_FUNC_ROWPLUS ||
            t == MATH_FUNC_MROW    || t == MATH_FUNC_MROWPLUS ||
            t == MATH_FUNC_LIST_X  || t == MATH_FUNC_LIST_Y);
}

static bool is_prefix(MathTokenType_t t)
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
static int precedence(MathTokenType_t t)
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

static bool is_right_assoc(MathTokenType_t t)
{
    return t == MATH_OP_POW;
}

/*---------------------------------------------------------------------------
 * Stage 1 — Tokenizer helpers
 *--------------------------------------------------------------------------*/

/* Handle the '-' after '^' special case: fold the sign into a negative number
 * literal so shunting-yard never tries to pop '^' before its right operand is
 * ready.  e.g. 2^-3 → tokens [2, ^, -3] rather than [2, ^, NEG, 3].
 * Returns CALC_OK with *matched==true if it consumed the token, false otherwise. */
static CalcError_t try_parse_neg_after_pow(const char **p, TokenList_t *out, bool *matched)
{
    *matched = false;
    if (**p != '-') return CALC_OK;
    if (out->count == 0) return CALC_OK;
    if (out->tokens[out->count - 1].type != MATH_OP_POW) return CALC_OK;
    if (!isdigit((unsigned char)(*p)[1]) && (*p)[1] != '.') return CALC_OK;

    char *end;
    double val = strtod(*p, &end);
    if (end == *p) return CALC_ERR_SYNTAX;
    if (out->count >= CALC_MAX_TOKENS) return CALC_ERR_OVERFLOW;
    out->tokens[out->count].type  = MATH_NUMBER;
    out->tokens[out->count].value = val;
    out->count++;
    *p = end;
    *matched = true;
    return CALC_OK;
}

/* Parse a standard numeric literal (digit or leading '.') at *p using strtof.
 * Returns CALC_OK with *matched==true if a number was consumed, false otherwise. */
static CalcError_t try_parse_standard_number(const char **p, TokenList_t *out, bool *matched)
{
    *matched = false;
    if (!isdigit((unsigned char)**p) && **p != '.') return CALC_OK;

    char *end;
    double val = strtod(*p, &end);
    if (end == *p) return CALC_ERR_SYNTAX;
    if (out->count >= CALC_MAX_TOKENS) return CALC_ERR_OVERFLOW;
    out->tokens[out->count].type  = MATH_NUMBER;
    out->tokens[out->count].value = val;
    out->count++;
    *p = end;
    *matched = true;
    return CALC_OK;
}

/* Try to tokenize a numeric literal at *p.
 * Handles plain numbers (digit or '.') and the '-' after '^' special case.
 * Returns CALC_OK with *matched==true on success, CALC_OK with *matched==false
 * if *p is not a number, or an error code on overflow/syntax. */
static CalcError_t try_tokenize_number(const char **p, TokenList_t *out, bool *matched)
{
    CalcError_t err;

    err = try_parse_neg_after_pow(p, out, matched);
    if (err != CALC_OK || *matched) return err;

    return try_parse_standard_number(p, out, matched);
}

/* Try to tokenize a named identifier or variable at *p.
 * Covers: ANS, X, T (param mode), matrix refs [A/B/C], T-transpose, pi,
 * rand, named functions (sin/cos/…), the 'e' constant, and user variables A–Z.
 * In param_mode=true, 'T'/'t' emits MATH_VAR_T (parametric free variable)
 * instead of going through the transpose/variable path.
 * Returns CALC_OK with *matched==true on success, CALC_OK with *matched==false
 * if *p is not a known identifier, or an error code on overflow. */
static CalcError_t try_tokenize_identifier(const char **p, TokenList_t *out,
                                            double ans, bool ans_is_matrix,
                                            bool param_mode,
                                            GraphEquation_t *nderiv_out,
                                            bool *matched)
{
    *matched = false;

    /* ANS */
    if (strncmp(*p, "ANS", 3) == 0) {
        if (out->count >= CALC_MAX_TOKENS) return CALC_ERR_OVERFLOW;
        if (ans_is_matrix) {
            out->tokens[out->count].type  = MATH_MATRIX_VAL;
            out->tokens[out->count].value = 3.0; /* ANS matrix slot */
        } else {
            out->tokens[out->count].type  = MATH_NUMBER;
            out->tokens[out->count].value = ans;
        }
        out->count++;
        *p += 3;
        *matched = true;
        return CALC_OK;
    }

    /* X variable — emit a placeholder token; actual value is supplied at eval time */
    if (**p == 'x' || **p == 'X') {
        if (out->count >= CALC_MAX_TOKENS) return CALC_ERR_OVERFLOW;
        out->tokens[out->count].type  = MATH_VAR_X;
        out->tokens[out->count].value = 0.0;
        out->count++;
        *p += 1;
        *matched = true;
        return CALC_OK;
    }

    /* Matrix references [A], [B], [C] — must be checked before the
       uppercase variable handler so 'A'/'B'/'C' are not consumed first.
       If '(' immediately follows ']', try to parse [M](row,col) element access
       (1-based indices, guidebook p. 6-10).  Fall through to whole-matrix ref
       if the peek fails (no int,int) pattern). */
    if ((*p)[0] == '[' &&
        ((*p)[1] == 'A' || (*p)[1] == 'B' || (*p)[1] == 'C') &&
        (*p)[2] == ']') {
        int slot = (*p)[1] - 'A';
        const char *after_bracket = *p + 3;
        if (*after_bracket == '(') {
            /* Peek ahead for (int,int) — 1-based row/col */
            char *end1, *end2;
            long row = strtol(after_bracket + 1, &end1, 10);
            if (end1 != after_bracket + 1 && *end1 == ',') {
                long col = strtol(end1 + 1, &end2, 10);
                if (end2 != end1 + 1 && *end2 == ')') {
                    /* Valid [M](r,c) element access */
                    const CalcMatrix_t *m = &calc_matrices[slot];
                    if (row < 1 || row > m->rows || col < 1 || col > m->cols)
                        return CALC_ERR_INVALID;
                    if (out->count >= CALC_MAX_TOKENS) return CALC_ERR_OVERFLOW;
                    out->tokens[out->count].type  = MATH_NUMBER;
                    out->tokens[out->count].value = m->data[row - 1][col - 1];
                    out->count++;
                    *p = end2 + 1; /* advance past ')' */
                    *matched = true;
                    return CALC_OK;
                }
            }
        }
        if (out->count >= CALC_MAX_TOKENS) return CALC_ERR_OVERFLOW;
        out->tokens[out->count].type  = MATH_MATRIX_VAL;
        out->tokens[out->count].value = (double)slot;
        out->count++;
        *p += 3;
        *matched = true;
        return CALC_OK;
    }

    /* Parametric free variable: T → MATH_VAR_T placeholder.
       Only active when param_mode=true; must be checked before the transpose
       check so 'T' is not consumed as a transpose operator in this context. */
    if (param_mode && (**p == 'T' || **p == 't')) {
        if (out->count >= CALC_MAX_TOKENS) return CALC_ERR_OVERFLOW;
        out->tokens[out->count].type  = MATH_VAR_T;
        out->tokens[out->count].value = 0.0;
        out->count++;
        (*p)++;
        *matched = true;
        return CALC_OK;
    }

    /* T immediately after a matrix value or ')' → transpose postfix operator.
       Must be checked before the uppercase variable handler; otherwise 'T'
       is consumed as user variable T. */
    if (**p == 'T' && out->count > 0) {
        MathTokenType_t prev = out->tokens[out->count - 1].type;
        if (prev == MATH_MATRIX_VAL || prev == MATH_PAREN_RIGHT) {
            if (out->count >= CALC_MAX_TOKENS) return CALC_ERR_OVERFLOW;
            out->tokens[out->count].type  = MATH_OP_TRANSPOSE;
            out->tokens[out->count].value = 0;
            out->count++;
            (*p)++;
            *matched = true;
            return CALC_OK;
        }
    }

    /* pi constant — accept both ASCII "pi" and UTF-8 π (0xCF 0x80) */
    if (strncmp(*p, "pi", 2) == 0 ||
        ((unsigned char)(*p)[0] == 0xCFu && (unsigned char)(*p)[1] == 0x80u)) {
        if (out->count >= CALC_MAX_TOKENS) return CALC_ERR_OVERFLOW;
        out->tokens[out->count].type  = MATH_NUMBER;
        out->tokens[out->count].value = CALC_PI_VALUE;
        out->count++;
        *p += 2; /* "pi" and UTF-8 π (0xCF 0x80) are both 2 bytes */
        *matched = true;
        return CALC_OK;
    }

    /* rand — zero-argument: evaluate immediately to a random [0, 1) number */
    if (strncmp(*p, "rand", 4) == 0) {
        if (out->count >= CALC_MAX_TOKENS) return CALC_ERR_OVERFLOW;
        out->tokens[out->count].type  = MATH_NUMBER;
        out->tokens[out->count].value = (double)rand() / ((double)RAND_MAX + 1.0);
        out->count++;
        *p += 4;
        *matched = true;
        return CALC_OK;
    }

    /* nDeriv(expr, X, val) — numerical derivative via symmetric difference quotient.
     * arg1 (the expression) is extracted here and compiled into s_nderiv_eq so it
     * can be evaluated at val±ε later.  We emit MATH_FUNC_NDERIV + MATH_PAREN_LEFT
     * and advance *p past arg1 and its trailing comma; args 2 and 3 (X and val) are
     * then tokenised normally by the main loop so ShuntingYard handles them as the
     * two stack operands that MATH_FUNC_NDERIV pops at eval time. */
    if (strncmp(*p, "nDeriv(", 7) == 0) {
        const char *arg1_start = *p + 7;
        const char *q          = arg1_start;
        int depth = 0;
        while (*q != '\0') {
            if      (*q == '(')                   { depth++; }
            else if (*q == ')' && depth == 0)     { break; }
            else if (*q == ')')                   { depth--; }
            else if (*q == ',' && depth == 0)     { break; }
            q++;
        }
        if (*q != ',') return CALC_ERR_SYNTAX;
        size_t arg1_len = (size_t)(q - arg1_start);
        if (arg1_len == 0 || arg1_len >= CALC_EXPR_MAX_LEN) return CALC_ERR_SYNTAX;
        char arg1_buf[CALC_EXPR_MAX_LEN];
        memcpy(arg1_buf, arg1_start, arg1_len);
        arg1_buf[arg1_len] = '\0';
        GraphEquation_t *nderiv_target = (nderiv_out != NULL) ? nderiv_out : &s_nderiv_eq;
        CalcError_t cerr = Calc_PrepareGraphEquation(arg1_buf, ans, nderiv_target);
        if (cerr != CALC_OK) return cerr;
        /* Count commas at depth 0 in the remaining args (q+1 to closing ')') to
         * determine whether the optional 4th ΔX argument is present.
         * nDeriv(expr, X, val)       → 1 comma → no ΔX (use default 1e-3)
         * nDeriv(expr, X, val, ΔX)  → 2 commas → ΔX present (use user value) */
        int remaining_commas = 0;
        {
            const char *r = q + 1; /* start of arg2 */
            int rd = 0;
            while (*r != '\0') {
                if      (*r == '(')              { rd++; }
                else if (*r == ')' && rd == 0)   { break; }
                else if (*r == ')')              { rd--; }
                else if (*r == ',' && rd == 0)   { remaining_commas++; }
                r++;
            }
        }
        bool has_eps_arg = (remaining_commas >= 2);
        if (out->count + 2 > CALC_MAX_TOKENS) return CALC_ERR_OVERFLOW;
        out->tokens[out->count].type  = MATH_FUNC_NDERIV;
        out->tokens[out->count].value = has_eps_arg ? 1.0 : 0.0;
        out->count++;
        out->tokens[out->count].type  = MATH_PAREN_LEFT;
        out->tokens[out->count].value = 0.0;
        out->count++;
        *p       = q + 1; /* skip arg1 and its trailing comma */
        *matched = true;
        return CALC_OK;
    }

    /* Named functions and binary-operator keywords.
       Longer names that share a prefix must appear first.
       Do NOT include '(' in the name — it is tokenized separately as
       MATH_PAREN_LEFT, which ShuntingYard needs to pop on ')'.
       R>P and P>R must appear before single-char 'R'/'P' variable checks. */
    static const struct { const char *name; MathTokenType_t type; } funcs[] = {
        { "R>P",  MATH_FUNC_R_TO_P },
        { "P>R",  MATH_FUNC_P_TO_R },
        /* Inverse trig — U+E001 (PUA \xEE\x80\x81) aliases must precede the
           plain "sin"/"cos"/"tan" entries (longer-prefix-first rule). */
        { "sin\xEE\x80\x81", MATH_FUNC_ASIN },  /* sin⁻¹( inserted by 2nd+SIN */
        { "cos\xEE\x80\x81", MATH_FUNC_ACOS },  /* cos⁻¹( inserted by 2nd+COS */
        { "tan\xEE\x80\x81", MATH_FUNC_ATAN },  /* tan⁻¹( inserted by 2nd+TAN */
        /* Hyperbolic — longer names first so "sinh" matches before "sin", etc. */
        { "asinh",   MATH_FUNC_ASINH    },
        { "acosh",   MATH_FUNC_ACOSH    },
        { "atanh",   MATH_FUNC_ATANH    },
        { "sinh",    MATH_FUNC_SINH     },
        { "cosh",    MATH_FUNC_COSH     },
        { "tanh",    MATH_FUNC_TANH     },
        { "sin",     MATH_FUNC_SIN      },
        { "cos",     MATH_FUNC_COS      },
        { "tan",     MATH_FUNC_TAN      },
        { "asin",    MATH_FUNC_ASIN     },
        { "acos",    MATH_FUNC_ACOS     },
        { "atan",    MATH_FUNC_ATAN     },
        { "ln",      MATH_FUNC_LN       },
        { "log",     MATH_FUNC_LOG      },
        { "\xE2\x88\x9A", MATH_FUNC_SQRT },
        { "\xC2\xB3\xE2\x88\x9A", MATH_FUNC_CBRT },   /* ³√ */
        { "abs",     MATH_FUNC_ABS      },
        { "exp",     MATH_FUNC_EXP      },
        { "round",   MATH_FUNC_ROUND    },
        { "iPart",   MATH_FUNC_IPART    },
        { "fPart",   MATH_FUNC_FPART    },
        { "int",     MATH_FUNC_INT      },
        { "nPr",     MATH_OP_NPR        },
        { "nCr",     MATH_OP_NCR        },
        /* Matrix functions — "*row+" must precede "*row" (longer match wins) */
        { "*row+",   MATH_FUNC_MROWPLUS },
        { "*row",    MATH_FUNC_MROW     },
        { "rowSwap", MATH_FUNC_ROWSWAP  },
        { "row+",    MATH_FUNC_ROWPLUS  },
        { "det",     MATH_FUNC_DET      },
        /* Stat list element access — {x}(n) and {y}(n) (1-based index) */
        { "{x}",     MATH_FUNC_LIST_X   },
        { "{y}",     MATH_FUNC_LIST_Y   },
    };

    for (int i = 0; i < (int)(sizeof(funcs)/sizeof(funcs[0])); i++) {
        size_t len = strlen(funcs[i].name);
        if (strncmp(*p, funcs[i].name, len) == 0) {
            if (out->count >= CALC_MAX_TOKENS) return CALC_ERR_OVERFLOW;
            out->tokens[out->count].type  = funcs[i].type;
            out->tokens[out->count].value = 0;
            out->count++;
            *p += len;
            *matched = true;
            return CALC_OK;
        }
    }

    /* e constant — Euler's number (must be after named-function check so
       "exp" is consumed above before we reach here) */
    if (**p == 'e') {
        if (out->count >= CALC_MAX_TOKENS) return CALC_ERR_OVERFLOW;
        out->tokens[out->count].type  = MATH_NUMBER;
        out->tokens[out->count].value = 2.71828182845905;
        out->count++;
        (*p)++;
        *matched = true;
        return CALC_OK;
    }

    /* r — radian postfix (guidebook p. 2-3/2-5: "interprets arg as radians").
       Must be after the named-function check so "rand"/"round" are consumed first.
       No MATH_VAR_R exists; lowercase 'r' is exclusively this postfix operator. */
    if (**p == 'r') {
        if (out->count >= CALC_MAX_TOKENS) return CALC_ERR_OVERFLOW;
        out->tokens[out->count].type  = MATH_OP_RADIAN;
        out->tokens[out->count].value = 0.0;
        out->count++;
        (*p)++;
        *matched = true;
        return CALC_OK;
    }

    /* Y₁–Y₄ equation references: "Y" + U+2081..U+2084 (E2 82 81..84).
     * Must be checked before the single-char uppercase variable handler so
     * 'Y' is not consumed alone. */
    if ((*p)[0] == 'Y' &&
        (unsigned char)(*p)[1] == 0xE2u &&
        (unsigned char)(*p)[2] == 0x82u &&
        (unsigned char)(*p)[3] >= 0x81u &&
        (unsigned char)(*p)[3] <= 0x84u) {
        uint8_t idx = (unsigned char)(*p)[3] - 0x81u;  /* 0=Y₁, 1=Y₂, 2=Y₃, 3=Y₄ */
        if (out->count >= CALC_MAX_TOKENS) return CALC_ERR_OVERFLOW;
        out->tokens[out->count].type  = (MathTokenType_t)(MATH_VAR_Y1 + idx);
        out->tokens[out->count].value = (double)idx;
        out->count++;
        *p += 4;
        *matched = true;
        return CALC_OK;
    }

    /* User variables A–Z (uppercase; skip X — handled above as graph var) */
    if (isupper((unsigned char)**p) && **p != 'X') {
        if (out->count >= CALC_MAX_TOKENS) return CALC_ERR_OVERFLOW;
        out->tokens[out->count].type  = MATH_NUMBER;
        out->tokens[out->count].value = calc_variables[**p - 'A'];
        out->count++;
        (*p)++;
        *matched = true;
        return CALC_OK;
    }

    /* θ variable — U+03B8, UTF-8: 0xCE 0xB8; stored at calc_variables[26] */
    if ((unsigned char)(*p)[0] == 0xCEu && (unsigned char)(*p)[1] == 0xB8u) {
        if (out->count >= CALC_MAX_TOKENS) return CALC_ERR_OVERFLOW;
        out->tokens[out->count].type  = MATH_NUMBER;
        out->tokens[out->count].value = calc_variables[26];
        out->count++;
        *p += 2;
        *matched = true;
        return CALC_OK;
    }

    return CALC_OK; /* no match */
}

/* Try to tokenize an operator at *p.
 * Covers UTF-8 multi-byte comparison operators and single-character operators.
 * Returns CALC_OK with *matched==true on success, CALC_OK with *matched==false
 * if *p is not a known operator, or an error code on overflow. */
static CalcError_t try_tokenize_operator(const char **p, TokenList_t *out, bool *matched)
{
    *matched = false;

    /* UTF-8 multi-byte comparison operators (must be checked before single-char) */

    /* U+00B0 ° — degree postfix (2-byte UTF-8 \xC2\xB0); checked before single-char */
    if ((unsigned char)(*p)[0] == 0xC2u && (unsigned char)(*p)[1] == 0xB0u) {
        if (out->count >= CALC_MAX_TOKENS) return CALC_ERR_OVERFLOW;
        out->tokens[out->count].type  = MATH_OP_DEGREE;
        out->tokens[out->count].value = 0.0;
        out->count++;
        *p += 2;
        *matched = true;
        return CALC_OK;
    }

    static const struct { const char *seq; MathTokenType_t type; } cmp3[] = {
        { "\xE2\x89\xA0", MATH_OP_NEQ }, /* U+2260 ≠ */
        { "\xE2\x89\xA5", MATH_OP_GTE }, /* U+2265 ≥ */
        { "\xE2\x89\xA4", MATH_OP_LTE }, /* U+2264 ≤ */
    };
    for (int i = 0; i < 3; i++) {
        if (strncmp(*p, cmp3[i].seq, 3) == 0) {
            if (out->count >= CALC_MAX_TOKENS) return CALC_ERR_OVERFLOW;
            out->tokens[out->count].type  = cmp3[i].type;
            out->tokens[out->count].value = 0.0;
            out->count++;
            *p += 3;
            *matched = true;
            return CALC_OK;
        }
    }

    /* Single-character operators */
    MathTokenType_t op_type;
    switch (**p) {
    case '+': op_type = MATH_OP_ADD;      break;
    case '=': op_type = MATH_OP_EQ;       break;
    case '>': op_type = MATH_OP_GT;       break;
    case '<': op_type = MATH_OP_LT;       break;
    case '-':
        /* Unary negation at the start, or after an operator, a left paren,
         * a comma or a prefix function ("abs -1.2", guidebook p. 2-2) */
        if (out->count == 0 ||
            is_operator(out->tokens[out->count - 1].type) ||
            is_function(out->tokens[out->count - 1].type) ||
            out->tokens[out->count - 1].type == MATH_PAREN_LEFT ||
            out->tokens[out->count - 1].type == MATH_COMMA) {
            op_type = MATH_OP_NEG;
        } else {
            op_type = MATH_OP_SUB;
        }
        break;
    case '*': op_type = MATH_OP_MUL;      break;
    case '/': op_type = MATH_OP_DIV;      break;
    case '^': op_type = MATH_OP_POW;      break;
    case '!': op_type = MATH_OP_FACT;     break;
    case '(': op_type = MATH_PAREN_LEFT;  break;
    case ')': op_type = MATH_PAREN_RIGHT; break;
    case ',': op_type = MATH_COMMA;       break;
    default:
        return CALC_OK; /* no match */
    }

    if (out->count >= CALC_MAX_TOKENS) return CALC_ERR_OVERFLOW;
    out->tokens[out->count].type  = op_type;
    out->tokens[out->count].value = 0;
    out->count++;
    (*p)++;
    *matched = true;
    return CALC_OK;
}

/*---------------------------------------------------------------------------
 * Stage 1 — Tokenizer
 *--------------------------------------------------------------------------*/

static CalcError_t Tokenize(const char *expr, double ans, bool ans_is_matrix,
                             bool param_mode, TokenList_t *out,
                             GraphEquation_t *nderiv_out,
                             uint16_t *err_offset_out)
{
    out->count = 0;
    const char *p = expr;

    while (*p != '\0') {
        if (isspace((unsigned char)*p)) { p++; continue; }

        bool matched;
        CalcError_t err;

        err = try_tokenize_number(&p, out, &matched);
        if (err != CALC_OK) { if (err_offset_out) *err_offset_out = (uint16_t)(p - expr); return err; }
        if (matched) continue;

        err = try_tokenize_identifier(&p, out, ans, ans_is_matrix, param_mode, nderiv_out, &matched);
        if (err != CALC_OK) { if (err_offset_out) *err_offset_out = (uint16_t)(p - expr); return err; }
        if (matched) continue;

        err = try_tokenize_operator(&p, out, &matched);
        if (err != CALC_OK) { if (err_offset_out) *err_offset_out = (uint16_t)(p - expr); return err; }
        if (matched) continue;

        if (err_offset_out) *err_offset_out = (uint16_t)(p - expr);
        return CALC_ERR_SYNTAX; /* Unknown character */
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

static CalcError_t ImplicitMulPass(TokenList_t *list)
{
    for (int i = 0; i < (int)list->count - 1; i++) {
        MathTokenType_t cur  = list->tokens[i].type;
        MathTokenType_t next = list->tokens[i + 1].type;

        bool cur_is_y  = (cur  >= MATH_VAR_Y1 && cur  <= MATH_VAR_Y4);
        bool next_is_y = (next >= MATH_VAR_Y1 && next <= MATH_VAR_Y4);
        bool cur_is_value  = (cur  == MATH_NUMBER || cur  == MATH_VAR_X ||
                              cur  == MATH_VAR_T  || cur_is_y ||
                              cur  == MATH_PAREN_RIGHT || cur  == MATH_MATRIX_VAL);
        bool next_is_factor = (next == MATH_NUMBER || next == MATH_VAR_X ||
                               next == MATH_VAR_T  || next_is_y ||
                               next == MATH_PAREN_LEFT ||
                               next == MATH_MATRIX_VAL || is_function(next));

        if (cur_is_value && next_is_factor) {
            if (list->count >= CALC_MAX_TOKENS)
                return CALC_ERR_OVERFLOW;
            /* Shift everything from i+1 onwards one position right */
            for (int j = (int)list->count; j > i + 1; j--)
                list->tokens[j] = list->tokens[j - 1];
            bool loose = (next == MATH_PAREN_LEFT || is_function(next));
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
 * prefix function that binds tighter (or as tight, when left-associative).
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
            if (top_prec < prec || (top_prec == prec && is_right_assoc(tok->type))) break;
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

static CalcError_t ShuntingYard(const TokenList_t *in, TokenList_t *out)
{
    MathToken_t op_stack[CALC_MAX_STACK];
    int         op_top = -1;
    out->count = 0;

    for (int i = 0; i < in->count; i++) {
        MathToken_t     tok = in->tokens[i];
        MathTokenType_t tt  = tok.type;
        CalcError_t     err = CALC_OK;

        if (tt == MATH_NUMBER || tt == MATH_VAR_X || tt == MATH_VAR_T ||
            tt == MATH_MATRIX_VAL || (tt >= MATH_VAR_Y1 && tt <= MATH_VAR_Y4) ||
            /* postfix operators apply at once to the value just output */
            tt == MATH_OP_FACT || tt == MATH_OP_TRANSPOSE ||
            tt == MATH_OP_DEGREE || tt == MATH_OP_RADIAN) {
            err = sy_emit(out, tok);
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
    if (n < 0)  return (double)NAN;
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
 * Stage 2c — Matrix math helpers
 *--------------------------------------------------------------------------*/

/** Determinant for any square matrix (1×1 through 6×6) via Gaussian elimination. */
static double mat_det(const CalcMatrix_t *m)
{
    int n = m->rows;
    double a[CALC_MATRIX_MAX_DIM][CALC_MATRIX_MAX_DIM];
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            a[i][j] = m->data[i][j];

    double det = 1.0;
    for (int col = 0; col < n; col++) {
        /* Partial pivoting */
        int pivot = col;
        double max_val = fabs(a[col][col]);
        for (int row = col + 1; row < n; row++) {
            if (fabs(a[row][col]) > max_val) {
                max_val = fabs(a[row][col]);
                pivot = row;
            }
        }
        if (max_val < CALC_SINGULARITY_EPS) return 0.0; /* singular */
        if (pivot != col) {
            for (int j = 0; j < n; j++) {
                double tmp = a[col][j]; a[col][j] = a[pivot][j]; a[pivot][j] = tmp;
            }
            det = -det;
        }
        det *= a[col][col];
        for (int row = col + 1; row < n; row++) {
            double factor = a[row][col] / a[col][col];
            for (int j = col; j < n; j++)
                a[row][j] -= factor * a[col][j];
        }
    }
    return det;
}

/** Transpose src into dst (dst may be the ANS slot, src must differ). */
static void mat_transpose(const CalcMatrix_t *src, CalcMatrix_t *dst)
{
    dst->rows = src->cols;
    dst->cols = src->rows;
    for (int r = 0; r < src->rows; r++)
        for (int c = 0; c < src->cols; c++)
            dst->data[c][r] = src->data[r][c];
}

/** Copy src to dst then swap rows r1 and r2 (0-based). */
static void mat_rowswap(const CalcMatrix_t *src, int r1, int r2, CalcMatrix_t *dst)
{
    *dst = *src;
    for (int c = 0; c < src->cols; c++) {
        double tmp        = dst->data[r1][c];
        dst->data[r1][c] = dst->data[r2][c];
        dst->data[r2][c] = tmp;
    }
}

/** Copy src to dst then add row[r2] into row[r1] (0-based). */
static void mat_rowplus(const CalcMatrix_t *src, int r1, int r2, CalcMatrix_t *dst)
{
    *dst = *src;
    for (int c = 0; c < src->cols; c++)
        dst->data[r1][c] += dst->data[r2][c];
}

/** Copy src to dst then multiply row[r] by scalar k (0-based). */
static void mat_mrow(double k, const CalcMatrix_t *src, int r, CalcMatrix_t *dst)
{
    *dst = *src;
    for (int c = 0; c < src->cols; c++)
        dst->data[r][c] *= k;
}

/** Copy src to dst then add k*row[r2] into row[r1] (0-based). */
static void mat_mrowplus(double k, const CalcMatrix_t *src, int r1, int r2,
                          CalcMatrix_t *dst)
{
    *dst = *src;
    for (int c = 0; c < src->cols; c++)
        dst->data[r1][c] += k * src->data[r2][c];
}

/** Element-wise add: A + B → dst.  Requires identical dimensions. */
static bool mat_add(const CalcMatrix_t *a, const CalcMatrix_t *b, CalcMatrix_t *dst)
{
    if (a->rows != b->rows || a->cols != b->cols) return false;
    dst->rows = a->rows; dst->cols = a->cols;
    for (int r = 0; r < a->rows; r++)
        for (int c = 0; c < a->cols; c++)
            dst->data[r][c] = a->data[r][c] + b->data[r][c];
    return true;
}

/** Element-wise subtract: A - B → dst.  Requires identical dimensions. */
static bool mat_sub(const CalcMatrix_t *a, const CalcMatrix_t *b, CalcMatrix_t *dst)
{
    if (a->rows != b->rows || a->cols != b->cols) return false;
    dst->rows = a->rows; dst->cols = a->cols;
    for (int r = 0; r < a->rows; r++)
        for (int c = 0; c < a->cols; c++)
            dst->data[r][c] = a->data[r][c] - b->data[r][c];
    return true;
}

/** Matrix multiply: A × B → dst.  Requires A.cols == B.rows. */
static bool mat_mul(const CalcMatrix_t *a, const CalcMatrix_t *b, CalcMatrix_t *dst)
{
    if (a->cols != b->rows) return false;
    dst->rows = a->rows; dst->cols = b->cols;
    for (int r = 0; r < a->rows; r++)
        for (int c = 0; c < b->cols; c++) {
            double sum = 0.0;
            for (int k = 0; k < a->cols; k++)
                sum += a->data[r][k] * b->data[k][c];
            dst->data[r][c] = sum;
        }
    return true;
}

/** Scalar × matrix: k * M → dst. */
static void mat_scale(double k, const CalcMatrix_t *m, CalcMatrix_t *dst)
{
    dst->rows = m->rows; dst->cols = m->cols;
    for (int r = 0; r < m->rows; r++)
        for (int c = 0; c < m->cols; c++)
            dst->data[r][c] = k * m->data[r][c];
}

/** Element-wise negate: -M → dst. */
static void mat_negate(const CalcMatrix_t *m, CalcMatrix_t *dst)
{
    dst->rows = m->rows; dst->cols = m->cols;
    for (int r = 0; r < m->rows; r++)
        for (int c = 0; c < m->cols; c++)
            dst->data[r][c] = -m->data[r][c];
}

/** Gauss-Jordan inversion: M^-1 → dst.  Returns false if M is singular. */
static bool mat_invert(const CalcMatrix_t *m, CalcMatrix_t *dst)
{
    int n = m->rows;
    if (n != m->cols) return false;
    double a[CALC_MATRIX_MAX_DIM][CALC_MATRIX_MAX_DIM * 2];
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++)
            a[i][j]     = m->data[i][j];
        for (int j = 0; j < n; j++)
            a[i][j + n] = (i == j) ? 1.0 : 0.0;
    }
    for (int col = 0; col < n; col++) {
        int pivot = col;
        double max_val = fabs(a[col][col]);
        for (int row = col + 1; row < n; row++) {
            if (fabs(a[row][col]) > max_val) {
                max_val = fabs(a[row][col]);
                pivot = row;
            }
        }
        if (max_val < CALC_SINGULARITY_EPS) return false;
        if (pivot != col) {
            for (int j = 0; j < 2 * n; j++) {
                double tmp = a[col][j]; a[col][j] = a[pivot][j]; a[pivot][j] = tmp;
            }
        }
        double diag = a[col][col];
        for (int j = 0; j < 2 * n; j++)
            a[col][j] /= diag;
        for (int row = 0; row < n; row++) {
            if (row == col) continue;
            double factor = a[row][col];
            for (int j = 0; j < 2 * n; j++)
                a[row][j] -= factor * a[col][j];
        }
    }
    dst->rows = n; dst->cols = n;
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            dst->data[i][j] = a[i][j + n];
    return true;
}

/*---------------------------------------------------------------------------
 * Stage 3 — RPN evaluator dispatch helpers
 *--------------------------------------------------------------------------*/

static inline void rpn_set_error(CalcResult_t *res, CalcError_t code, const char *msg)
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
        rpn_set_error(res, CALC_ERR_DOMAIN, "Domain error");
        return false;
    }
    if (fabs(*v) >= CALC_RESULT_MAX) {
        rpn_set_error(res, CALC_ERR_RESULT_OVERFLOW, "Overflow");
        return false;
    }
    if (fabs(*v) < CALC_RESULT_MIN) *v = 0.0;
    return true;
}

static inline bool rpn_push(double *stack, bool *is_matrix, int *top,
                             double val, bool mat, CalcResult_t *res)
{
    if (*top >= CALC_MAX_STACK - 1) {
        rpn_set_error(res, CALC_ERR_OVERFLOW, "Stack overflow");
        return false;
    }
    stack[++(*top)] = val;
    is_matrix[*top] = mat;
    return true;
}

/* Matrix-specific operations: transpose, det, row ops, round, matrix arithmetic. */

#define MAT_ERR(res, code, msg) do { rpn_set_error((res), (code), (msg)); return false; } while(0)

static bool eval_mat_transpose(double *stack, bool *is_matrix, int *top, CalcResult_t *res)
{
    if (*top < 0 || !is_matrix[*top]) MAT_ERR(res, CALC_ERR_SYNTAX, "Syntax error");
    int idx = round_to_int(stack[*top]);
    if (idx < 0 || idx >= CALC_MATRIX_COUNT) MAT_ERR(res, CALC_ERR_DOMAIN, "Bad matrix index");
    mat_transpose(&calc_matrices[idx], &calc_matrices[3]);
    stack[*top] = 3.0; is_matrix[*top] = true;
    return true;
}

static bool eval_mat_det(double *stack, bool *is_matrix, int *top, CalcResult_t *res)
{
    if (*top < 0 || !is_matrix[*top]) MAT_ERR(res, CALC_ERR_SYNTAX, "Syntax error");
    int idx = round_to_int(stack[*top]);
    if (idx < 0 || idx >= CALC_MATRIX_COUNT) MAT_ERR(res, CALC_ERR_DOMAIN, "Bad matrix index");
    const CalcMatrix_t *dm = &calc_matrices[idx];
    if (dm->rows != dm->cols) MAT_ERR(res, CALC_ERR_DOMAIN, "det: need square");
    stack[*top] = mat_det(dm); is_matrix[*top] = false;
    return true;
}

static bool eval_mat_rowswap(double *stack, bool *is_matrix, int *top, CalcResult_t *res)
{
    if (*top < 2) MAT_ERR(res, CALC_ERR_SYNTAX, "Syntax error");
    int r2 = round_to_int(stack[(*top)--]) - 1; /* 1-based → 0-based */
    int r1 = round_to_int(stack[(*top)--]) - 1;
    int idx = round_to_int(stack[*top]);
    if (!is_matrix[*top] || idx < 0 || idx >= CALC_MATRIX_COUNT ||
        r1 < 0 || r1 >= calc_matrices[idx].rows ||
        r2 < 0 || r2 >= calc_matrices[idx].rows)
        MAT_ERR(res, CALC_ERR_DOMAIN, "Bad row index");
    mat_rowswap(&calc_matrices[idx], r1, r2, &calc_matrices[3]);
    stack[*top] = 3.0; is_matrix[*top] = true;
    return true;
}

static bool eval_mat_rowplus(double *stack, bool *is_matrix, int *top, CalcResult_t *res)
{
    if (*top < 2) MAT_ERR(res, CALC_ERR_SYNTAX, "Syntax error");
    int r2 = round_to_int(stack[(*top)--]) - 1;
    int r1 = round_to_int(stack[(*top)--]) - 1;
    int idx = round_to_int(stack[*top]);
    if (!is_matrix[*top] || idx < 0 || idx >= CALC_MATRIX_COUNT ||
        r1 < 0 || r1 >= calc_matrices[idx].rows ||
        r2 < 0 || r2 >= calc_matrices[idx].rows)
        MAT_ERR(res, CALC_ERR_DOMAIN, "Bad row index");
    mat_rowplus(&calc_matrices[idx], r1, r2, &calc_matrices[3]);
    stack[*top] = 3.0; is_matrix[*top] = true;
    return true;
}

static bool eval_mat_mrow(double *stack, bool *is_matrix, int *top, CalcResult_t *res)
{
    if (*top < 2) MAT_ERR(res, CALC_ERR_SYNTAX, "Syntax error");
    int   r   = round_to_int(stack[(*top)--]) - 1;
    int   idx = round_to_int(stack[(*top)--]);
    double k   = stack[*top];
    if (is_matrix[*top] || idx < 0 || idx >= CALC_MATRIX_COUNT ||
        r < 0 || r >= calc_matrices[idx].rows)
        MAT_ERR(res, CALC_ERR_DOMAIN, "Bad row index");
    mat_mrow(k, &calc_matrices[idx], r, &calc_matrices[3]);
    stack[*top] = 3.0; is_matrix[*top] = true;
    return true;
}

static bool eval_mat_mrowplus(double *stack, bool *is_matrix, int *top, CalcResult_t *res)
{
    if (*top < 3) MAT_ERR(res, CALC_ERR_SYNTAX, "Syntax error");
    int   r2  = round_to_int(stack[(*top)--]) - 1;
    int   r1  = round_to_int(stack[(*top)--]) - 1;
    int   idx = round_to_int(stack[(*top)--]);
    double k   = stack[*top];
    if (is_matrix[*top] || idx < 0 || idx >= CALC_MATRIX_COUNT ||
        r1 < 0 || r1 >= calc_matrices[idx].rows ||
        r2 < 0 || r2 >= calc_matrices[idx].rows)
        MAT_ERR(res, CALC_ERR_DOMAIN, "Bad row index");
    mat_mrowplus(k, &calc_matrices[idx], r1, r2, &calc_matrices[3]);
    stack[*top] = 3.0; is_matrix[*top] = true;
    return true;
}

static bool eval_mat_round(double *stack, bool *is_matrix, int *top, CalcResult_t *res)
{
    if (*top < 1) MAT_ERR(res, CALC_ERR_SYNTAX, "Syntax error");
    double decimals = stack[(*top)--];
    double factor   = pow(10.0, decimals);
    if (is_matrix[*top]) {
        int idx = round_to_int(stack[*top]);
        if (idx < 0 || idx >= CALC_MATRIX_COUNT) MAT_ERR(res, CALC_ERR_DOMAIN, "Bad matrix index");
        const CalcMatrix_t *src = &calc_matrices[idx];
        CalcMatrix_t       *dst = &calc_matrices[3];
        dst->rows = src->rows; dst->cols = src->cols;
        for (int r = 0; r < src->rows; r++)
            for (int c = 0; c < src->cols; c++)
                dst->data[r][c] = round(src->data[r][c] * factor) / factor;
        stack[*top] = 3.0; /* is_matrix[*top] stays true */
    } else {
        stack[*top] = round(stack[*top] * factor) / factor;
        is_matrix[*top] = false;
    }
    return true;
}

static bool eval_mat_arith(MathTokenType_t type, double *stack, bool *is_matrix, int *top,
                            CalcResult_t *res)
{
    if (*top < 1) MAT_ERR(res, CALC_ERR_SYNTAX, "Syntax error");
    bool  b_mat = is_matrix[*top];
    bool  a_mat = is_matrix[*top - 1];
    double bv = stack[(*top)--];
    double av = stack[*top];
    CalcMatrix_t *dst = &calc_matrices[3];
    if (a_mat && b_mat) {
        int ia = round_to_int(av), ib = round_to_int(bv);
        if (ia < 0 || ia >= CALC_MATRIX_COUNT || ib < 0 || ib >= CALC_MATRIX_COUNT)
            MAT_ERR(res, CALC_ERR_DOMAIN, "Bad matrix index");
        bool ok = (type == MATH_OP_ADD) ? mat_add(&calc_matrices[ia], &calc_matrices[ib], dst)
                : (type == MATH_OP_SUB) ? mat_sub(&calc_matrices[ia], &calc_matrices[ib], dst)
                :                         mat_mul(&calc_matrices[ia], &calc_matrices[ib], dst);
        if (!ok) MAT_ERR(res, CALC_ERR_DOMAIN, "Dimension mismatch");
    } else if (type == MATH_OP_MUL) {
        double k   = a_mat ? bv : av;
        int   idx = round_to_int(a_mat ? av : bv);
        if (idx < 0 || idx >= CALC_MATRIX_COUNT) MAT_ERR(res, CALC_ERR_DOMAIN, "Bad matrix index");
        mat_scale(k, &calc_matrices[idx], dst);
    } else {
        MAT_ERR(res, CALC_ERR_DOMAIN, "Matrix op error");
    }
    stack[*top] = 3.0;
    is_matrix[*top] = true;
    return true;
}

#undef MAT_ERR

#define MAT_ERR(res, code, msg) do { rpn_set_error((res), (code), (msg)); return false; } while(0)

static bool eval_mat_negate(double *stack, bool *is_matrix, int *top, CalcResult_t *res)
{
    if (*top < 0 || !is_matrix[*top]) MAT_ERR(res, CALC_ERR_SYNTAX, "Syntax error");
    int idx = round_to_int(stack[*top]);
    if (idx < 0 || idx >= CALC_MATRIX_COUNT) MAT_ERR(res, CALC_ERR_DOMAIN, "Bad matrix index");
    mat_negate(&calc_matrices[idx], &calc_matrices[3]);
    stack[*top] = 3.0; is_matrix[*top] = true;
    return true;
}

static bool eval_mat_pow(double *stack, bool *is_matrix, int *top, CalcResult_t *res)
{
    if (*top < 1) MAT_ERR(res, CALC_ERR_SYNTAX, "Syntax error");
    double exp_val = stack[(*top)--];
    int   idx     = round_to_int(stack[*top]);
    if (!is_matrix[*top] || idx < 0 || idx >= CALC_MATRIX_COUNT)
        MAT_ERR(res, CALC_ERR_SYNTAX, "Syntax error");
    const CalcMatrix_t *src = &calc_matrices[idx];
    if (src->rows != src->cols) MAT_ERR(res, CALC_ERR_DOMAIN, "Matrix must be square");
    int exp_int = round_to_int(exp_val);
    if (exp_int == -1) {
        if (!mat_invert(src, &calc_matrices[3])) MAT_ERR(res, CALC_ERR_DOMAIN, "Singular matrix");
    } else if (exp_int == 2) {
        if (!mat_mul(src, src, &calc_matrices[3])) MAT_ERR(res, CALC_ERR_DOMAIN, "Dimension mismatch");
    } else {
        MAT_ERR(res, CALC_ERR_DOMAIN, "Matrix exponent not supported");
    }
    stack[*top] = 3.0; is_matrix[*top] = true;
    return true;
}

#undef MAT_ERR

static bool eval_matrix_func(MathTokenType_t type,
                              double *stack, bool *is_matrix, int *top,
                              CalcResult_t *res)
{
    if (type == MATH_OP_TRANSPOSE)  return eval_mat_transpose(stack, is_matrix, top, res);
    if (type == MATH_FUNC_DET)      return eval_mat_det      (stack, is_matrix, top, res);
    if (type == MATH_FUNC_ROWSWAP)  return eval_mat_rowswap  (stack, is_matrix, top, res);
    if (type == MATH_FUNC_ROWPLUS)  return eval_mat_rowplus  (stack, is_matrix, top, res);
    if (type == MATH_FUNC_MROW)     return eval_mat_mrow     (stack, is_matrix, top, res);
    if (type == MATH_FUNC_MROWPLUS) return eval_mat_mrowplus (stack, is_matrix, top, res);
    if (type == MATH_FUNC_ROUND)    return eval_mat_round    (stack, is_matrix, top, res);
    return eval_mat_arith(type, stack, is_matrix, top, res);
}

/* sin, cos, tan of x radians. At a multiple of π/2 (to 12 digits) the
 * result is exact, as on the TI-81: sin π = 0, not 1.2E-16, and tan 90° is a
 * domain error rather than 1.6E16. Returns false only for that tan case. */
static bool eval_trig(MathTokenType_t type, double x, double *out)
{
    double q = x / (CALC_PI_VALUE / 2.0);
    double k = round(q);
    if (fabs(q - k) <= 1e-12 * fmax(1.0, fabs(q)) && fabs(k) < 1e15) {
        int quarter = (int)fmod(fmod(k, 4.0) + 4.0, 4.0);   /* 0..3 */
        static const double sin_q[4] = { 0.0, 1.0, 0.0, -1.0 };
        static const double cos_q[4] = { 1.0, 0.0, -1.0, 0.0 };
        if (type == MATH_FUNC_SIN) { *out = sin_q[quarter]; return true; }
        if (type == MATH_FUNC_COS) { *out = cos_q[quarter]; return true; }
        if (quarter % 2 == 1) return false;                   /* tan of an odd multiple of 90° */
        *out = 0.0;
        return true;
    }
    *out = (type == MATH_FUNC_SIN) ? sin(x) : (type == MATH_FUNC_COS) ? cos(x) : tan(x);
    return true;
}

/* Scalar unary operators and single-argument math functions. */
static bool eval_unary_func(MathTokenType_t type,
                             double *stack, bool *is_matrix, int *top,
                             double deg_factor, CalcResult_t *res)
{
#define MERR(code, msg) do { rpn_set_error(res, (code), (msg)); return false; } while(0)
    if (*top < 0) MERR(CALC_ERR_SYNTAX, "Syntax error");
    double a = stack[*top];
    switch (type) {
    case MATH_OP_NEG:      stack[*top] = -a;                      break;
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
    case MATH_FUNC_ATAN:   stack[*top] = atan(a) / deg_factor;  break;
    case MATH_FUNC_SINH:   stack[*top] = sinh(a);               break;
    case MATH_FUNC_COSH:   stack[*top] = cosh(a);               break;
    case MATH_FUNC_TANH:   stack[*top] = tanh(a);               break;
    case MATH_FUNC_ASINH:  stack[*top] = asinh(a);              break;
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
    case MATH_FUNC_CBRT:   stack[*top] = cbrt(a);               break;
    case MATH_FUNC_SQRT:
        if (a < 0.0) MERR(CALC_ERR_IMAGINARY, "Imaginary result");   /* ERROR 03 */
        stack[*top] = sqrt(a);
        break;
    case MATH_FUNC_ABS:    stack[*top] = fabs(a);               break;
    case MATH_FUNC_EXP:    stack[*top] = exp(a);                break;
    case MATH_FUNC_IPART:  stack[*top] = trunc(a);              break;
    case MATH_FUNC_FPART:  stack[*top] = a - trunc(a);          break;
    case MATH_FUNC_INT:    stack[*top] = floor(a);              break;
    case MATH_FUNC_LIST_X: {
        if (!s_stat_get_x || !s_stat_get_len) MERR(CALC_ERR_DOMAIN, "Domain error: {x}");
        int n = round_to_int(a);
        if (n < 1 || n > s_stat_get_len()) MERR(CALC_ERR_DOMAIN, "Domain error: {x}");
        stack[*top] = s_stat_get_x(n);
        break;
    }
    case MATH_FUNC_LIST_Y: {
        if (!s_stat_get_y || !s_stat_get_len) MERR(CALC_ERR_DOMAIN, "Domain error: {y}");
        int n = round_to_int(a);
        if (n < 1 || n > s_stat_get_len()) MERR(CALC_ERR_DOMAIN, "Domain error: {y}");
        stack[*top] = s_stat_get_y(n);
        break;
    }
    default:               break;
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
    if (*top < 1) { rpn_set_error(res, CALC_ERR_SYNTAX, "Syntax error"); return false; }
    /* Compare at the TI-81's 13 stored digits, so .1+.2=.3 is true as on the
     * original, not false as raw binary doubles would say. */
    double b = round_to_stored_digits(stack[(*top)--]);
    double a = round_to_stored_digits(stack[*top]);
    switch (type) {
    case MATH_OP_EQ:  stack[*top] = (a == b) ? 1.0 : 0.0; break;
    case MATH_OP_NEQ: stack[*top] = (a != b) ? 1.0 : 0.0; break;
    case MATH_OP_GT:  stack[*top] = (a >  b) ? 1.0 : 0.0; break;
    case MATH_OP_GTE: stack[*top] = (a >= b) ? 1.0 : 0.0; break;
    case MATH_OP_LT:  stack[*top] = (a <  b) ? 1.0 : 0.0; break;
    case MATH_OP_LTE: stack[*top] = (a <= b) ? 1.0 : 0.0; break;
    default:          break;
    }
    is_matrix[*top] = false;
    return true;
}

/* Scalar binary arithmetic: +, -, *, /, ^, nPr, nCr. */
static bool eval_binary_op(MathTokenType_t type,
                            double *stack, bool *is_matrix, int *top,
                            CalcResult_t *res)
{
#define MERR(code, msg) do { rpn_set_error(res, (code), (msg)); return false; } while(0)
    if (*top < 1) MERR(CALC_ERR_SYNTAX, "Syntax error");
    double b = stack[(*top)--];
    double a = stack[*top];
    switch (type) {
    case MATH_OP_ADD:  stack[*top] = a + b; break;
    case MATH_OP_SUB:  stack[*top] = a - b; break;
    case MATH_OP_MUL:  stack[*top] = a * b; break;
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

/* 1=pushed (caller should continue), 0=not a push operand (fall through to dispatch), -1=error. */
static int rpn_eval_push(const MathToken_t *tok, double x_val, double t_val,
                          bool angle_degrees,
                          double *stack, bool *is_matrix, int *top, CalcResult_t *res)
{
    MathTokenType_t tt = tok->type;
    if (tt == MATH_NUMBER)
        return rpn_push(stack, is_matrix, top, tok->value, false, res) ? 1 : -1;
    if (tt == MATH_VAR_X)
        return rpn_push(stack, is_matrix, top, x_val, false, res) ? 1 : -1;
    if (tt == MATH_VAR_T)
        return rpn_push(stack, is_matrix, top, t_val, false, res) ? 1 : -1;
    if (tt >= MATH_VAR_Y1 && tt <= MATH_VAR_Y4) {
        uint8_t idx = (uint8_t)(tt - MATH_VAR_Y1);
        double y_val = 0.0;
        if (s_yeq != NULL && idx < s_yeq_count &&
            s_yeq[idx][0] != '\0' && s_y_eval_depth == 0) {
            s_y_eval_depth++;
            CalcResult_t yr = Calc_EvaluateAt(s_yeq[idx], x_val, 0.0, angle_degrees);
            s_y_eval_depth--;
            if (yr.error != CALC_OK) { *res = yr; return -1; }
            y_val = yr.value;
        }
        return rpn_push(stack, is_matrix, top, y_val, false, res) ? 1 : -1;
    }
    if (tt == MATH_MATRIX_VAL)
        return rpn_push(stack, is_matrix, top, tok->value, true, res) ? 1 : -1;
    return 0;
}

/* 1=handled (caller should continue), 0=not a special op (fall through), -1=error.
 * Covers R>P / P>R (coordinate conversion with variable side-effects) and nDeriv. */
static int rpn_eval_special(MathToken_t tok, double *stack, bool *is_matrix, int *top,
                              bool angle_degrees, const GraphEquation_t *nderiv_eq,
                              CalcResult_t *res)
{
    MathTokenType_t tt = tok.type;
    if (tt == MATH_FUNC_R_TO_P || tt == MATH_FUNC_P_TO_R) {
        if (*top < 1) { rpn_set_error(res, CALC_ERR_SYNTAX, "Syntax error"); return -1; }
        double b = stack[(*top)--];
        double a = stack[*top];
        if (tt == MATH_FUNC_R_TO_P) {
            double r     = sqrt(a * a + b * b);
            double theta = atan2(b, a);
            if (angle_degrees) theta *= (180.0 / CALC_PI_VALUE); /* degrees ↔ radians */
            calc_variables['R' - 'A'] = r;
            calc_variables[26]        = theta;
            stack[*top] = r;
        } else {
            double theta_rad = angle_degrees ? b * (CALC_PI_VALUE / 180.0) : b;
            double x = a * cos(theta_rad);
            double y = a * sin(theta_rad);
            calc_variables['X' - 'A'] = x;
            calc_variables['Y' - 'A'] = y;
            stack[*top] = x;
        }
        is_matrix[*top] = false;
        return 1;
    }
    if (tt == MATH_FUNC_NDERIV) {
        /* Stack on entry (3-arg form): [X_ref, val] (top = val).
         * Stack on entry (4-arg form): [X_ref, val, eps] (top = eps).
         * tok.value == 1.0 signals the optional 4th ΔX argument was supplied;
         * tok.value == 0.0 means no ΔX — fall back to the default 1e-3. */
        bool has_eps_arg = (tok.value != 0.0);
        int min_stack    = has_eps_arg ? 2 : 1;
        if (*top < min_stack) { rpn_set_error(res, CALC_ERR_SYNTAX, "Syntax error"); return -1; }
        double eps = 1e-3;
        if (has_eps_arg) {
            eps = stack[(*top)--];
            if (eps <= 0.0 || !isfinite(eps)) eps = 1e-3;
        }
        double val = stack[(*top)--];
        (*top)--; /* discard X_ref */
        CalcResult_t fp = Calc_EvalGraphEquation(nderiv_eq, val + eps, angle_degrees);
        if (fp.error != CALC_OK) { *res = fp; return -1; }
        CalcResult_t fm = Calc_EvalGraphEquation(nderiv_eq, val - eps, angle_degrees);
        if (fm.error != CALC_OK) { *res = fm; return -1; }
        double deriv = (fp.value - fm.value) / (2.0 * eps);
        return rpn_push(stack, is_matrix, top, deriv, false, res) ? 1 : -1;
    }
    return 0;
}

/*---------------------------------------------------------------------------
 * Stage 3 — RPN evaluator
 *--------------------------------------------------------------------------*/

/* Apply one operator or function token to the stack. */
static bool eval_operator(MathTokenType_t tt, double *stack, bool *is_matrix, int *top,
                          double deg_factor, CalcResult_t *res)
{
    /* Route ADD/SUB/MUL to matrix handler when either operand is a matrix */
    bool mat_arith = (tt == MATH_OP_ADD || tt == MATH_OP_SUB || tt == MATH_OP_MUL)
                     && *top >= 1 && (is_matrix[*top] || is_matrix[*top - 1]);
    /* Route NEG to matrix handler when the operand is a matrix */
    bool mat_neg = (tt == MATH_OP_NEG) && *top >= 0 && is_matrix[*top];
    /* Route POW to matrix handler when the base (below exponent) is a matrix */
    bool mat_pow = (tt == MATH_OP_POW) && *top >= 1 && is_matrix[*top - 1];

    bool ok;
    if (tt == MATH_OP_TRANSPOSE || tt == MATH_FUNC_DET     ||
        tt == MATH_FUNC_ROWSWAP || tt == MATH_FUNC_ROWPLUS  ||
        tt == MATH_FUNC_MROW    || tt == MATH_FUNC_MROWPLUS ||
        tt == MATH_FUNC_ROUND   || mat_arith)
    {
        ok = eval_matrix_func(tt, stack, is_matrix, top, res);
    } else if (mat_neg) {
        ok = eval_mat_negate(stack, is_matrix, top, res);
    } else if (mat_pow) {
        ok = eval_mat_pow(stack, is_matrix, top, res);
    } else if (tt == MATH_OP_NEG  || tt == MATH_OP_FACT   ||
               tt == MATH_OP_DEGREE || tt == MATH_OP_RADIAN ||
               is_function(tt)) {
        ok = eval_unary_func(tt, stack, is_matrix, top, deg_factor, res);
    } else if (tt == MATH_OP_EQ  || tt == MATH_OP_NEQ || tt == MATH_OP_GT  ||
               tt == MATH_OP_GTE || tt == MATH_OP_LT  || tt == MATH_OP_LTE) {
        ok = eval_comparison(tt, stack, is_matrix, top, res);
    } else {
        ok = eval_binary_op(tt, stack, is_matrix, top, res);
    }
    return ok;
}

static CalcResult_t EvaluateRPN_ex(const TokenList_t *rpn, double x_val, double t_val,
                                    bool angle_degrees, const GraphEquation_t *nderiv_eq)
{
    CalcResult_t res = { 0.0, CALC_OK, "", false, 0, 0 };

    double stack[CALC_MAX_STACK];
    bool  is_matrix[CALC_MAX_STACK];
    int   top = -1;

    double deg_factor = angle_degrees ? (CALC_PI_VALUE / 180.0) : 1.0;

    for (int i = 0; i < rpn->count; i++) {
        MathToken_t     tok = rpn->tokens[i];
        MathTokenType_t tt  = tok.type;

        int r = rpn_eval_push(&tok, x_val, t_val, angle_degrees, stack, is_matrix, &top, &res);
        if (r < 0) return res;
        if (r == 0) {
            r = rpn_eval_special(tok, stack, is_matrix, &top, angle_degrees, nderiv_eq, &res);
            if (r < 0) return res;
        }
        if (r == 0 && !eval_operator(tt, stack, is_matrix, &top, deg_factor, &res)) return res;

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

/* Backward-compat wrapper: uses module-level s_nderiv_eq (populated at parse time). */
static CalcResult_t EvaluateRPN(const TokenList_t *rpn, double x_val, double t_val,
                                bool angle_degrees)
{
    return EvaluateRPN_ex(rpn, x_val, t_val, angle_degrees, &s_nderiv_eq);
}

/*---------------------------------------------------------------------------
 * Public API
 *--------------------------------------------------------------------------*/

/**
 * @brief Evaluates an infix expression string.
 *
 * Passes the stored value of variable X as x_val so that bare references
 * to "X" in regular (non-graph) mode use whatever was last stored via STO→X.
 *
 * @param expr          Null-terminated infix expression e.g. "3+sin(45)*2"
 * @param ans           Current ANS value substituted for "ANS" in expression
 * @param angle_degrees True for degrees, false for radians
 * @return              CalcResult_t containing value or error
 */
CalcResult_t Calc_Evaluate(const char *expr, double ans, bool ans_is_matrix,
                           bool angle_degrees)
{
    CalcResult_t res = { 0.0, CALC_OK, "", false, 0, 0 };

    if (expr == NULL || strlen(expr) == 0) {
        res.error = CALC_ERR_SYNTAX;
        strncpy(res.error_msg, "Empty expression",
                sizeof(res.error_msg) - 1);
        return res;
    }

    TokenList_t infix  = { .count = 0 };
    TokenList_t postfix = { .count = 0 };

    uint16_t tok_offset = 0;
    CalcError_t err = Tokenize(expr, ans, ans_is_matrix, false, &infix, NULL, &tok_offset);
    if (err != CALC_OK) {
        res.error        = err;
        res.error_offset = tok_offset;
        strncpy(res.error_msg, "Tokenize error",
                sizeof(res.error_msg) - 1);
        return res;
    }

    err = ImplicitMulPass(&infix);
    if (err != CALC_OK) {
        res.error = err;
        strncpy(res.error_msg, "Expression too long",
                sizeof(res.error_msg) - 1);
        return res;
    }

    err = ShuntingYard(&infix, &postfix);
    if (err != CALC_OK) {
        res.error = err;
        strncpy(res.error_msg, "Syntax error",
                sizeof(res.error_msg) - 1);
        return res;
    }

    return EvaluateRPN(&postfix, calc_variables['X' - 'A'], 0.0, angle_degrees);
}

/**
 * @brief Evaluates an infix expression with a specific value substituted for X.
 *
 * Used by the graphing subsystem so that each pixel column can pass its own
 * x coordinate, independent of the stored variable value.
 *
 * @param expr          Null-terminated infix expression in terms of x
 * @param x_val         Value to substitute for the variable x/X
 * @param ans           Current ANS value substituted for "ANS" in expression
 * @param angle_degrees True for degrees, false for radians
 * @return              CalcResult_t containing value or error
 */
CalcResult_t Calc_EvaluateAt(const char *expr, double x_val,
                              double ans, bool angle_degrees)
{
    CalcResult_t res = { 0.0, CALC_OK, "", false, 0, 0 };

    if (expr == NULL || strlen(expr) == 0) {
        res.error = CALC_ERR_SYNTAX;
        strncpy(res.error_msg, "Empty expression",
                sizeof(res.error_msg) - 1);
        return res;
    }
    TokenList_t infix   = { .count = 0 };
    TokenList_t postfix = { .count = 0 };
    /* Graph context is always scalar — ANS cannot be a matrix in Y= equations */
    CalcError_t err = Tokenize(expr, ans, false, false, &infix, NULL, NULL);
    if (err != CALC_OK) {
        res.error = err;
        strncpy(res.error_msg, "Tokenize error",
                sizeof(res.error_msg) - 1);
        return res;
    }
    err = ImplicitMulPass(&infix);
    if (err != CALC_OK) {
        res.error = err;
        strncpy(res.error_msg, "Expression too long",
                sizeof(res.error_msg) - 1);
        return res;
    }
    err = ShuntingYard(&infix, &postfix);
    if (err != CALC_OK) {
        res.error = err;
        strncpy(res.error_msg, "Syntax error",
                sizeof(res.error_msg) - 1);
        return res;
    }
    return EvaluateRPN(&postfix, x_val, 0.0, angle_degrees);
}

/* Post-processes a C scientific-notation string (e.g. "1.234568e+04") into
 * TI-81 style: uppercase E, no leading zeros in exponent, no '+' sign.
 * Operates in-place; buf_len guards the re-written exponent digits. */
static void fix_sci_exponent(char *buf, size_t buf_len)
{
    char *e = strchr(buf, 'e');
    if (e == NULL) return;
    *e = 'E';
    char *p = e + 1;
    int sign = 1;
    if (*p == '+') { p++; }
    else if (*p == '-') { sign = -1; p++; }
    int exp_val = atoi(p) * sign;
    snprintf(e + 1, buf_len - (size_t)(e + 1 - buf), "%d", exp_val);
}

/* Trims trailing zeros (and bare decimal point) from a decimal string in-place. */
static void trim_trailing_zeros(char *buf)
{
    char *dot = strchr(buf, '.');
    if (dot == NULL) return;
    char *end = buf + strlen(buf) - 1;
    while (end > dot && *end == '0') *end-- = '\0';
    if (*end == '.') *end = '\0';
}

/* TI-81 drops the leading zero of a fraction: "0.5" -> ".5", "-0.5" -> "-.5". */
static void drop_leading_zero(char *buf)
{
    char *p = (buf[0] == '-') ? buf + 1 : buf;
    if (p[0] == '0' && p[1] == '.') memmove(p, p + 1, strlen(p + 1) + 1);
}

/* Scientific notation: one digit before the point. fix_decimals < 0 means
 * Float (10 significant digits, trailing zeros trimmed). */
static void format_sci(double value, int fix_decimals, char *buf, size_t buf_len)
{
    int dec = (fix_decimals >= 0) ? fix_decimals : CALC_DISPLAY_DIGITS - 1;
    char tmp[40];
    snprintf(tmp, sizeof(tmp), "%.*e", dec, value);
    char *e = strchr(tmp, 'e');
    char exponent[8];
    snprintf(exponent, sizeof(exponent), "%s", e);
    *e = '\0';
    if (fix_decimals < 0) trim_trailing_zeros(tmp);
    snprintf(buf, buf_len, "%s%s", tmp, exponent);
    fix_sci_exponent(buf, buf_len);
}

/* Engineering notation: exponent a multiple of 3, 1–3 digits before the point. */
static void format_eng(double value, int fix_decimals, char *buf, size_t buf_len)
{
    /* Round to the displayed digits first, so 999.9999999999 becomes 1E3, not 1000E0. */
    char tmp[40];
    snprintf(tmp, sizeof(tmp), "%.*e", CALC_DISPLAY_DIGITS - 1, value);
    int exp10 = atoi(strchr(tmp, 'e') + 1);
    int eng_exp = exp10 - (((exp10 % 3) + 3) % 3);
    double mantissa = value / pow(10.0, eng_exp);
    int int_digits = exp10 - eng_exp + 1;
    int dec = (fix_decimals >= 0) ? fix_decimals : CALC_DISPLAY_DIGITS - int_digits;
    snprintf(tmp, sizeof(tmp), "%.*f", dec, mantissa);
    if (fix_decimals < 0) trim_trailing_zeros(tmp);
    drop_leading_zero(tmp);
    snprintf(buf, buf_len, "%sE%d", tmp, eng_exp);
}

/**
 * @brief Format a number for display, following the MODE settings
 *        (guidebook p. 1-15).
 *
 * Normal: up to 10 significant digits, no leading zero before the point
 *         (".5"). Switches to Sci for that result when the value needs more
 *         than 10 digits before the point or |value| < .001.
 * Sci:    one digit before the point, "1.23456764E3".
 * Eng:    exponent a multiple of 3, "12.34567E3".
 * Float shows up to 10 significant digits with trailing zeros trimmed;
 * Fix N shows exactly N decimals in all three formats.
 */
void Calc_FormatResult(double value, char *buf, uint8_t buf_len)
{
    int fix_decimals = (calc_decimal_mode > 0) ? (int)calc_decimal_mode - 1 : -1;

    if (value == 0.0 || !isfinite(value)) {   /* -0 shows as 0; inf/NaN never reach here (ERROR 01) */
        snprintf(buf, buf_len, "0");
        return;
    }
    if (calc_notation_mode == 1) { format_sci(value, fix_decimals, buf, buf_len); return; }
    if (calc_notation_mode == 2) { format_eng(value, fix_decimals, buf, buf_len); return; }

    /* Normal: find the decimal exponent after rounding to 10 significant digits. */
    char tmp[40];
    snprintf(tmp, sizeof(tmp), "%.*e", CALC_DISPLAY_DIGITS - 1, value);
    int exp10 = atoi(strchr(tmp, 'e') + 1);
    if (exp10 >= CALC_DISPLAY_DIGITS || fabs(value) < CALC_SCI_LO) {
        format_sci(value, fix_decimals, buf, buf_len);
        return;
    }

    if (fix_decimals < 0) {
        snprintf(tmp, sizeof(tmp), "%.*f", CALC_DISPLAY_DIGITS - 1 - exp10, value);
        trim_trailing_zeros(tmp);
    } else {
        snprintf(tmp, sizeof(tmp), "%.*f", fix_decimals, value);
    }
    if (strcmp(tmp, "-0") == 0) snprintf(tmp, sizeof(tmp), "0");   /* -0.0001 in Fix 0 */
    drop_leading_zero(tmp);
    snprintf(buf, buf_len, "%s", tmp);
}

/*---------------------------------------------------------------------------
 * CalcResult_t string formatting — no ANS side-effect
 *--------------------------------------------------------------------------*/

void Calc_FormatResultStr(const CalcResult_t *r, char *buf, int buf_size)
{
    memset(buf, 0, (size_t)buf_size);
    if (r->error != CALC_OK) {
        strncpy(buf, r->error_msg, (size_t)(buf_size - 1));
        buf[buf_size - 1] = '\0';
        return;
    }
    if (r->has_matrix) {
        const CalcMatrix_t *m = &calc_matrices[r->matrix_idx];
        int pos = 0;
        for (int row = 0; row < (int)m->rows && pos < buf_size - 2; row++) {
            if (row > 0 && pos < buf_size - 1) buf[pos++] = '\n';
            if (pos < buf_size - 1) buf[pos++] = '[';
            for (int col = 0; col < (int)m->cols; col++) {
                char cell[12];
                Calc_FormatResult(m->data[row][col], cell, sizeof(cell));
                cell[8] = '\0';  /* Limit cell width to 8 chars */
                if (col > 0 && pos < buf_size - 1) buf[pos++] = ' ';
                int cl = (int)strlen(cell);
                if (pos + cl < buf_size - 1) {
                    memcpy(&buf[pos], cell, (size_t)cl);
                    pos += cl;
                }
            }
            if (pos < buf_size - 1) buf[pos++] = ']';
        }
        buf[pos] = '\0';
    } else {
        Calc_FormatResult(r->value, buf, (uint8_t)buf_size);
    }
}

/*---------------------------------------------------------------------------
 * Error string API
 *--------------------------------------------------------------------------*/

const char *Calc_GetErrorString(CalcError_t err)
{
    switch (err) {
    case CALC_OK:                 return "";
    case CALC_ERR_RESULT_OVERFLOW: return "ERROR 01 MATH";
    case CALC_ERR_DIV_ZERO:       return "ERROR 02 MATH";
    case CALC_ERR_IMAGINARY:      return "ERROR 03 MATH";
    case CALC_ERR_DOMAIN:         return "ERROR 04 MATH";
    case CALC_ERR_MATRIX_OP:      return "ERROR 05 MATH";
    case CALC_ERR_SYNTAX:         return "ERROR 06 SYNTAX";
    case CALC_ERR_OVERFLOW:       return "ERROR 07 MEMORY";
    case CALC_ERR_UNDEFINED:      return "ERROR 08 MEMORY";
    case CALC_ERR_RANGE:          return "ERROR 11 RANGE";
    case CALC_ERR_ZOOM:           return "ERROR 12 ZOOM";
    case CALC_ERR_BREAK:          return "ERROR 13 BREAK";
    case CALC_ERR_PRGM_NO_LABEL:  return "ERROR 14 PRGM";
    case CALC_ERR_PRGM_NESTING:   return "ERROR 15 PRGM";
    case CALC_ERR_INVALID:        return "ERROR 16 INVALID";
    default:                      return "ERROR";
    }
}

/*---------------------------------------------------------------------------
 * Graph equation cache API
 *--------------------------------------------------------------------------*/

CalcError_t Calc_PrepareGraphEquation(const char *expr, double ans,
                                      GraphEquation_t *out)
{
    if (expr == NULL || out == NULL) return CALC_ERR_SYNTAX;

    TokenList_t infix   = { .count = 0 };
    TokenList_t postfix = { .count = 0 };

    /* Graph context: ANS is always scalar, X emits MATH_VAR_X placeholder */
    CalcError_t err = Tokenize(expr, ans, false, false, &infix, NULL, NULL);
    if (err != CALC_OK) return err;

    err = ImplicitMulPass(&infix);
    if (err != CALC_OK) return err;

    err = ShuntingYard(&infix, &postfix);
    if (err != CALC_OK) return err;

    /* Copy postfix into the public GraphEquation_t (same memory layout) */
    out->count = postfix.count;
    for (uint8_t i = 0; i < postfix.count; i++)
        out->tokens[i] = postfix.tokens[i];

    return CALC_OK;
}

CalcResult_t Calc_EvalGraphEquation(const GraphEquation_t *eq, double x_val,
                                    bool angle_degrees)
{
    /* GraphEquation_t and TokenList_t share the same memory layout */
    return EvaluateRPN((const TokenList_t *)eq, x_val, 0.0, angle_degrees);
}

CalcError_t Calc_PrepareParamEquation(const char *expr, double ans,
                                      GraphEquation_t *out)
{
    if (expr == NULL || out == NULL) return CALC_ERR_SYNTAX;

    TokenList_t infix   = { .count = 0 };
    TokenList_t postfix = { .count = 0 };

    /* Parametric context: 'T'/'t' emits MATH_VAR_T placeholder */
    CalcError_t err = Tokenize(expr, ans, false, true, &infix, NULL, NULL);
    if (err != CALC_OK) return err;

    err = ImplicitMulPass(&infix);
    if (err != CALC_OK) return err;

    err = ShuntingYard(&infix, &postfix);
    if (err != CALC_OK) return err;

    out->count = postfix.count;
    for (uint8_t i = 0; i < postfix.count; i++)
        out->tokens[i] = postfix.tokens[i];

    return CALC_OK;
}

CalcResult_t Calc_EvalParamEquation(const GraphEquation_t *eq, double t_val,
                                    bool angle_degrees)
{
    /* x_val = stored X variable (not overridden in param mode); t_val is the
       parametric free variable substituted for every MATH_VAR_T token. */
    return EvaluateRPN((const TokenList_t *)eq,
                       calc_variables['X' - 'A'], t_val, angle_degrees);
}

/*---------------------------------------------------------------------------
 * Unified parse/eval API  (Calc_Parse + Calc_Eval)
 *--------------------------------------------------------------------------*/

CalcError_t Calc_Parse(const char *expr, double ans, bool ans_is_matrix,
                       bool param_mode, ParsedExpr_t *out)
{
    if (expr == NULL || out == NULL) return CALC_ERR_SYNTAX;

    TokenList_t infix   = { .count = 0 };
    TokenList_t postfix = { .count = 0 };

    out->nested.count = 0; /* cleared here; populated inside Tokenize if nDeriv present */

    CalcError_t err = Tokenize(expr, ans, ans_is_matrix, param_mode, &infix, &out->nested, NULL);
    if (err != CALC_OK) return err;

    err = ImplicitMulPass(&infix);
    if (err != CALC_OK) return err;

    err = ShuntingYard(&infix, &postfix);
    if (err != CALC_OK) return err;

    out->postfix.count = postfix.count;
    for (uint8_t i = 0; i < postfix.count; i++)
        out->postfix.tokens[i] = postfix.tokens[i];

    return CALC_OK;
}

CalcResult_t Calc_Eval(const ParsedExpr_t *parsed, double x_val, double t_val,
                       bool angle_degrees)
{
    if (parsed == NULL) {
        CalcResult_t res = { 0.0, CALC_ERR_SYNTAX, "Null parsed expr", false, 0, 0 };
        return res;
    }
    return EvaluateRPN_ex((const TokenList_t *)&parsed->postfix, x_val, t_val,
                          angle_degrees, &parsed->nested);
}
