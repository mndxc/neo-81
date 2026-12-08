/**
 * @file    calc_engine.h
 * @brief   Calculator expression parser and evaluator interface.
 *
 * Implements a two-pass expression evaluator:
 *   1. Tokenizer  — splits an infix expression string into math tokens
 *   2. Shunting-yard — converts infix tokens to postfix (RPN)
 *   3. RPN evaluator — evaluates the postfix token stream
 *
 * Supports: basic arithmetic, parentheses, power, trig functions,
 * logarithms, sqrt, abs, and the Ans variable.
 */

#ifndef CALC_ENGINE_H
#define CALC_ENGINE_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/** π, to every digit a double holds (2π shows as 6.283185307, p. 3-16). */
#define CALC_PI_VALUE 3.14159265358979323846

/*---------------------------------------------------------------------------
 * Symbols in expression text
 *
 * Each symbol a key types as a group is written so that no sequence of
 * single keys types the same text: the editors step over it and delete it
 * whole (guidebook p. 1-13), and the engine never mistakes typed letters
 * for it (A, N, S is A*N*S, not Ans). U+E001-E00B are private-use glyphs in
 * the display font: ⁻¹ and the negation sign are drawn for them, the others
 * look like E, 1, 0, ³ and (the statistics variables' n, a, b, r and ²)
 * n, a, b, r, ².
 *--------------------------------------------------------------------------*/

#define CALC_SYM_ANS    "Ans"                         /* [2nd][ANS] */
#define CALC_SYM_NEG    "\xEE\x80\x8B"                /* [(-)]: a raised short minus, not [-] (p. 1-9) */
#define CALC_SYM_SQUARE "\xC2\xB2"                    /* ² [x²] */
#define CALC_SYM_CUBE   "\xC2\xB3"                    /* ³ MATH 3 */
#define CALC_SYM_INV    "\xEE\x80\x81"                /* ⁻¹ [x⁻¹], also in sin⁻¹ */
#define CALC_SYM_EE     "\xEE\x80\x82"                /* E of [EE]: 1E3 */
#define CALC_SYM_TEN    "\xEE\x80\x83\xEE\x80\x84"    /* the 10 of [10^x] */
#define CALC_SYM_CBRT   "\xEE\x80\x85\xE2\x88\x9A"    /* ³√ MATH 4 */
#define CALC_SYM_R_TO_P "R\xE2\x96\xB6P"              /* R▶P */
#define CALC_SYM_P_TO_R "P\xE2\x96\xB6R"              /* P▶R */

/** The statistical results variables of the VARS XY, Σ and LR menus, in
 *  their menu order (guidebook p. 7-10). Calc_StatVarName gives each one's
 *  symbol; a line reads its value when it runs (p. 7-11). */
typedef enum {
    CALC_STAT_N,
    CALC_STAT_MEAN_X,
    CALC_STAT_SX,
    CALC_STAT_SIGMA_X,     /* XY */
    CALC_STAT_MEAN_Y,
    CALC_STAT_SY,
    CALC_STAT_SIGMA_Y,
    CALC_STAT_SUM_X,
    CALC_STAT_SUM_X2,
    CALC_STAT_SUM_Y,
    CALC_STAT_SUM_Y2,   /* Σ */
    CALC_STAT_SUM_XY,
    CALC_STAT_A,
    CALC_STAT_B,
    CALC_STAT_R,                                 /* LR */
    CALC_STAT_VAR_COUNT
} CalcStatVar_t;

/** The symbol of a statistics variable: n, x̄, Sx ... Σxy, a, b, r. */
const char *Calc_StatVarName(CalcStatVar_t v);

/** The VARS DIM and RNG variables, in their menu order (guidebook p. 6-11,
 *  3-17). Calc_SysVarName gives each one's name; a line reads its value when
 *  it runs, and a store sets it ("5→Xmin", "2→Arow"). The matrix dimensions
 *  are the context's own; Dim{x} and the RANGE variables go through
 *  CalcContext_t.sys_get / sys_set. */
typedef enum {
    CALC_DIM_AROW,
    CALC_DIM_ACOL,
    CALC_DIM_BROW,
    CALC_DIM_BCOL,
    CALC_DIM_CROW,
    CALC_DIM_CCOL,
    CALC_DIM_X,          /* DIM: Dim{x}, the data list's length */
    CALC_RNG_XMIN,
    CALC_RNG_XMAX,
    CALC_RNG_XSCL,
    CALC_RNG_YMIN,
    CALC_RNG_YMAX,
    CALC_RNG_YSCL,
    CALC_RNG_XRES,
    CALC_RNG_TMIN,
    CALC_RNG_TMAX,
    CALC_RNG_TSTEP,      /* RNG */
    CALC_SYS_VAR_COUNT
} CalcSysVar_t;

/** The name of a DIM or RNG variable: Arow ... Dim{x}, Xmin ... Tstep. */
const char *Calc_SysVarName(CalcSysVar_t v);

/*---------------------------------------------------------------------------
 * Constants
 *--------------------------------------------------------------------------*/

#define CALC_MAX_TOKENS   64
#define CALC_MAX_STACK    32
#define CALC_EXPR_MAX_LEN 64

/* Matrix dimensions */
#define CALC_MATRIX_MAX_DIM 6  /* Maximum 6×6; actual size stored in rows/cols */
#define CALC_MATRIX_COUNT   5  /* [A]=0 [B]=1 [C]=2, then Ans and the temporary: not persisted */
#define CALC_MATRIX_ANS     3  /* Ans, when it holds a matrix */
#define CALC_MATRIX_TEMP    4  /* the one temporary matrix an expression may make (p. 6-6) */

/*---------------------------------------------------------------------------
 * Types
 *--------------------------------------------------------------------------*/

/** Up-to-6×6 double matrix — shared between calc_engine and calculator_core. */
typedef struct {
    double  data[CALC_MATRIX_MAX_DIM][CALC_MATRIX_MAX_DIM];
    uint8_t rows;
    uint8_t cols;
} CalcMatrix_t;

typedef enum {
    CALC_OK = 0,
    /* TI-81 error 01 MATH — numerical result or intermediate >= 1E100 */
    CALC_ERR_RESULT_OVERFLOW,
    /* TI-81 error 02 MATH — division by zero */
    CALC_ERR_DIV_ZERO,
    /* TI-81 error 03 MATH — result is imaginary (sqrt(-1), asin(>1)…) */
    CALC_ERR_IMAGINARY,
    /* TI-81 error 04 MATH — invalid argument or undefined intermediate */
    CALC_ERR_DOMAIN,
    /* TI-81 error 05 MATH — incompatible matrix dimensions for operation */
    CALC_ERR_MATRIX_OP,
    /* TI-81 error 06 SYNTAX — mismatched parens, bad expression structure */
    CALC_ERR_SYNTAX,
    /* TI-81 error 07 MEMORY — expression too complex (token/stack overflow) */
    CALC_ERR_OVERFLOW,
    /* TI-81 error 08 MEMORY — referenced variable not defined */
    CALC_ERR_UNDEFINED,
    /* TI-81 error 11 RANGE — Xmax <= Xmin or Ymax <= Ymin */
    CALC_ERR_RANGE,
    /* TI-81 error 12 ZOOM — zoom magnitude out of numerical range */
    CALC_ERR_ZOOM,
    /* TI-81 error 13 BREAK — ON key pressed during execution */
    CALC_ERR_BREAK,
    /* TI-81 error 14 PRGM — Goto label not found */
    CALC_ERR_PRGM_NO_LABEL,
    /* TI-81 error 15 PRGM — subroutine nesting exceeds 10 */
    CALC_ERR_PRGM_NESTING,
    /* TI-81 error 16 INVALID — invalid dimension, Xres, or subscript */
    CALC_ERR_INVALID,
    /* TI-81 error 18 INVALID — a statistical analysis with fewer than two
     * data points, or a 1-Var frequency that isn't a whole number >= 0 */
    CALC_ERR_STAT,
} CalcError_t;

typedef enum {
    MATH_NUMBER,
    MATH_VAR_X,             /* X variable — value substituted at evaluation time */
    MATH_VAR_T,             /* T variable — parametric free variable, substituted at eval time */
    MATH_OP_ADD,
    MATH_OP_SUB,
    MATH_OP_MUL,
    MATH_OP_DIV,
    MATH_OP_POW,
    MATH_OP_NEG,            /* Unary negation */
    MATH_FUNC_SIN,
    MATH_FUNC_COS,
    MATH_FUNC_TAN,
    MATH_FUNC_ASIN,
    MATH_FUNC_ACOS,
    MATH_FUNC_ATAN,
    MATH_FUNC_SINH,
    MATH_FUNC_COSH,
    MATH_FUNC_TANH,
    MATH_FUNC_ASINH,
    MATH_FUNC_ACOSH,
    MATH_FUNC_ATANH,
    MATH_FUNC_LN,
    MATH_FUNC_LOG,
    MATH_FUNC_SQRT,
    MATH_FUNC_CBRT,         /* ³√ — cube root */
    MATH_FUNC_ABS,
    MATH_FUNC_EXP,          /* e^x */
    MATH_FUNC_ROUND,        /* round( — round to nearest integer */
    MATH_FUNC_IPART,        /* iPart( — integer part (truncate toward zero) */
    MATH_FUNC_FPART,        /* fPart( — fractional part */
    MATH_FUNC_INT,          /* int(   — floor (greatest integer) */
    MATH_FUNC_R_TO_P,       /* R▶P(x,y) — rect→polar; stores R,θ; returns R */
    MATH_FUNC_P_TO_R,       /* P▶R(r,θ) — polar→rect; stores X,Y; returns X */
    MATH_PAREN_LEFT,
    MATH_PAREN_RIGHT,
    /* Comparison operators — return 1.0 (true) or 0.0 (false) */
    MATH_OP_EQ,             /* =  */
    MATH_OP_NEQ,            /* ≠  U+2260 */
    MATH_OP_GT,             /* >  */
    MATH_OP_GTE,            /* ≥  U+2265 */
    MATH_OP_LT,             /* <  */
    MATH_OP_LTE,            /* ≤  U+2264 */
    /* PRB operators */
    MATH_OP_FACT,           /* !  — factorial (postfix unary) */
    MATH_OP_NPR,            /* nPr — permutations (binary) */
    MATH_OP_NCR,            /* nCr — combinations (binary) */
    /* Angle-override postfix operators (guidebook p. 2-3/2-5) */
    MATH_OP_DEGREE,         /* °  U+00B0 — interpret arg as degrees regardless of mode */
    MATH_OP_RADIAN,         /* r  (lowercase) — interpret arg as radians regardless of mode */
    /* Y= equation references — evaluated at x_val when encountered in RPN */
    MATH_VAR_Y1,   /* Y₁ — evaluates graph_state.equations[0] at x_val */
    MATH_VAR_Y2,   /* Y₂ */
    MATH_VAR_Y3,   /* Y₃ */
    MATH_VAR_Y4,   /* Y₄ */
    /* Parametric equation references (p. 9-10) — evaluated at t_val, in the
     * order X₁t Y₁t X₂t Y₂t X₃t Y₃t */
    MATH_VAR_X1T,
    MATH_VAR_Y1T,
    MATH_VAR_X2T,
    MATH_VAR_Y2T,
    MATH_VAR_X3T,
    MATH_VAR_Y3T,
    /* Matrix value reference — value field holds matrix index (0=A, 1=B, 2=C, 3=ANS) */
    MATH_MATRIX_VAL,
    /* Matrix operations */
    MATH_FUNC_DET,          /* det( — 1 arg: matrix → scalar */
    MATH_OP_TRANSPOSE,      /* T   — postfix unary: matrix → matrix */
    MATH_FUNC_ROWSWAP,      /* rowSwap( — 3 args: matrix, r1, r2 → matrix */
    MATH_FUNC_ROWPLUS,      /* row+( — 3 args: matrix, r1, r2 → matrix (row[r1]+=row[r2]) */
    MATH_FUNC_MROW,         /* *row( — 3 args: k, matrix, r → matrix (row[r]*=k) */
    MATH_FUNC_MROWPLUS,     /* *row+( — 4 args: k, matrix, r1, r2 → matrix (row[r1]+=k*row[r2]) */
    MATH_FUNC_NDERIV,       /* NDeriv(expr,ΔX) at X, value 2; old nDeriv(expr,X,val[,dx]), 0/1 (calc_parse.c) */
    MATH_FUNC_LIST_X,       /* {x}(n) — nth stat x data point (1-based) */
    MATH_FUNC_LIST_Y,       /* {y}(n) — nth stat y data point (1-based) */
    MATH_COMMA,             /* , — argument separator (consumed by shunting_yard, never in RPN) */
    /* Implied multiplication (guidebook p. 1-8). Inserted by the parser, emitted
     * to RPN as MATH_OP_MUL; the two kinds differ only in priority. */
    MATH_OP_IMUL_TIGHT,     /* second factor a number, variable or matrix: 2π, 4B (above functions) */
    MATH_OP_IMUL_LOOSE,     /* second factor a function or '(': 3log 4, 2(1+2) (below functions) */
    /* x², x³, x⁻¹: postfix, above ^ (p. 1-8); value holds the power. The
     * parser emits it to RPN as the power and MATH_OP_POW. */
    MATH_OP_POSTFIX_POW,
    /* No MATH_TOKEN_COUNT sentinel — this enum is never iterated; values appear only in
     * switch() dispatch tables. Adding a count would require updating every switch() default. */
} MathTokenType_t;

typedef struct {
    MathTokenType_t type;
    double          value;  /* Only used when type == MATH_NUMBER */
} MathToken_t;

/**
 * @brief Cached postfix (RPN) form of a Y= equation.
 *        The postfix half of a ParsedExpr_t.
 *        Stores MATH_VAR_X tokens so X is substituted at evaluation time, not at
 *        parse time — allows the postfix to be reused across all pixel columns.
 */
typedef struct {
    MathToken_t tokens[CALC_MAX_TOKENS];
    uint8_t     count;
} GraphEquation_t;

typedef struct {
    double      value;          /* Computed scalar result */
    CalcError_t error;          /* Error code, CALC_OK if successful */
    char        error_msg[24];  /* Human readable error string */
    bool        has_matrix;     /* True if result is a matrix, not a scalar */
    uint8_t     matrix_idx;     /* Index into calc_matrices[] when has_matrix is true */
    uint16_t    error_offset;   /* Byte offset in source expression where fault was detected.
                                 * Populated for CALC_ERR_SYNTAX and CALC_ERR_OVERFLOW only.
                                 * 0 for all other error codes (domain/math errors have no source location).
                                 * NOTE: 0 is also a valid byte offset — distinguish via the error field. */
} CalcResult_t;

/**
 * @brief Pre-parsed expression ready for repeated evaluation.
 *
 * Produced by Calc_Parse(); consumed by Calc_Eval(). Separates the
 * tokenize+shunting-yard pass (done once per equation) from the RPN
 * evaluation pass (done once per call or 240× per graph render column).
 *
 * The @c nested field holds the inner expression compiled from nDeriv()'s
 * first argument. Its count is 0 when the expression contains no nDeriv().
 */
typedef struct {
    GraphEquation_t postfix;        /* shunting-yard output */
    GraphEquation_t nested;         /* nDeriv inner expression, if any */
    uint16_t        error_offset;   /* when Calc_Parse fails: the byte where it stopped
                                     * (SYNTAX and OVERFLOW; 0 for other errors) */
} ParsedExpr_t;

/*---------------------------------------------------------------------------
 * Calculator context
 *--------------------------------------------------------------------------*/

#define CALC_VAR_COUNT 27   /* A–Z, then θ */
#define CALC_VAR_THETA 26

/**
 * @brief Everything an evaluation reads or writes: the user's variables and
 *        matrices, ANS, the MODE settings, and where to find Y= and stat data.
 *
 * The engine has no globals; every call takes a context. The firmware has
 * one (CalcState_Get()); a test makes its own with CalcContext_Init().
 * Evaluation writes to it: R>P stores R and θ, P>R stores X and Y, and a
 * matrix an operation makes goes to matrices[CALC_MATRIX_TEMP]. It does not
 * update ANS: that is the caller's decision (CalcState_SetAnsMatrix copies a
 * matrix result to matrices[CALC_MATRIX_ANS]).
 */
typedef struct {
    double       vars[CALC_VAR_COUNT];           /* A–Z by (letter - 'A'); θ at CALC_VAR_THETA */
    CalcMatrix_t matrices[CALC_MATRIX_COUNT];    /* [A] [B] [C], Ans, the temporary */
    double       ans;                            /* scalar, or the matrix index when ans_is_matrix */
    bool         ans_is_matrix;

    bool    degrees;                        /* MODE: Deg (true) or Rad */
    uint8_t decimal_mode;                   /* MODE: 0 Float, 1..10 Fix 0..9 */
    uint8_t notation;                       /* MODE: 0 Normal, 1 Sci, 2 Eng */

    const char (*y_equations)[64];               /* Y₁..Y₄ text for Y references, or NULL */
    uint8_t y_count;
    const char (*param_x)[64];                   /* X₁t..X₃t text for references, or NULL */
    const char (*param_y)[64];                   /* Y₁t..Y₃t */
    uint8_t param_count;
    double (*stat_x)(int n);                 /* {x}(n), 1-based, or NULL */
    double (*stat_y)(int n);                 /* {y}(n), 1-based, or NULL */
    int (*stat_len)(void);
    bool (*stat_set)(bool y_list, int n, double value);  /* →{x}(n), →{y}(n); false if n is out of range */
    bool (*stat_var)(CalcStatVar_t v, double *out);      /* false (or NULL): not calculated, ERROR 08 */
    bool (*sys_get)(CalcSysVar_t v, double *out);        /* Dim{x}, RNG; false (or NULL): ERROR 08 */
    CalcError_t (*sys_set)(CalcSysVar_t v, double value); /* →Dim{x}, →Xmin...; NULL: ERROR 06 */

    /* Engine workspace, not state: kept here so an evaluation needs little stack. */
    uint8_t      y_depth;
    ParsedExpr_t work[2];                        /* [0] Calc_Evaluate, [1] a Y reference */
} CalcContext_t;

/** Zeroed variables, 3×3 zero matrices, Float, Normal, Radian, nothing registered. */
void CalcContext_Init(CalcContext_t *ctx);

/*---------------------------------------------------------------------------
 * Evaluation
 *--------------------------------------------------------------------------*/

/**
 * @brief Parse and evaluate an expression, e.g. "3.76/(-7.9+√5)+2log 45".
 *
 * X is the stored variable X. On a syntax error, error_offset is the byte
 * where the parser stopped.
 */
CalcResult_t Calc_Evaluate(CalcContext_t *ctx, const char *expr);

/** @brief As Calc_Evaluate, with X = x_val (graph trace, DrawF). */
CalcResult_t Calc_EvaluateAt(CalcContext_t *ctx, const char *expr, double x_val);

/**
 * @brief Parse once, for an expression evaluated many times (a graph: 240
 *        columns). Variables are read now; X and (with param_mode) T are
 *        left as placeholders for Calc_Eval.
 */
CalcError_t Calc_Parse(const CalcContext_t *ctx, const char *expr, bool param_mode,
                       ParsedExpr_t *out);

/** @brief Evaluate a parsed expression with X = x_val and T = t_val. */
CalcResult_t Calc_Eval(CalcContext_t *ctx, const ParsedExpr_t *parsed,
                       double x_val, double t_val);

/*---------------------------------------------------------------------------
 * Display
 *--------------------------------------------------------------------------*/

/**
 * @brief A number as the TI-81 shows it in the context's MODE: 10 digits,
 *        leading zero dropped (.5), Sci/Eng/Fix as set (guidebook p. 1-15),
 *        its signs CALC_SYM_NEG (⁻5, 1E⁻5). Needs up to 24 bytes.
 */
void Calc_FormatResult(const CalcContext_t *ctx, double value, char *buf, uint8_t buf_len);

/** A matrix cell shows at most this many characters; CALC_CELL_BUF holds one. */
#define CALC_CELL_CHARS 8
#define CALC_CELL_BUF   24

/** @brief Calc_FormatResult cut to CALC_CELL_CHARS characters, for a matrix cell. */
void Calc_FormatCell(const CalcContext_t *ctx, double value, char *buf, uint8_t buf_len);

/**
 * @brief Each '-' in the number text @p buf (@p buf_len bytes) becomes
 *        CALC_SYM_NEG, as the TI-81 shows a negative number (p. 1-9).
 *        Calc_FormatResult does this itself. Truncates if it does not fit.
 */
void Calc_ShowNegSigns(char *buf, size_t buf_len);

/** @brief The value of number text as Calc_FormatResult writes it, or as a
 *         number editor holds it (CALC_SYM_NEG for its signs). */
double Calc_NumberTextValue(const char *s);

/**
 * @brief Make formatted numbers in @p buf (@p buf_len bytes) expression text:
 *        each exponent's E becomes CALC_SYM_EE, so it reads as part of its
 *        number and not as the variable E. Truncates if it does not fit.
 */
void Calc_NumberTextToExpr(char *buf, size_t buf_len);

/**
 * @brief A result as text: the error message, a matrix as rows "[1 2]\n[3 4]",
 *        or the number. Does not touch ANS.
 */
void Calc_FormatResultStr(const CalcContext_t *ctx, const CalcResult_t *r,
                          char *buf, int buf_size);

/** @brief "ERROR 06 SYNTAX" and so on; "" for CALC_OK. */
const char *Calc_GetErrorString(CalcError_t err);

#endif /* CALC_ENGINE_H */
