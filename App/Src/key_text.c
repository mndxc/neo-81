/**
 * @file    key_text.c
 * @brief   The text each key inserts into an expression (see key_text.h).
 */
#include "key_text.h"
#include "calc_engine.h"   /* CALC_SYM_* */
#include <stddef.h>
#include <string.h>

_Static_assert(TOKEN_9 - TOKEN_0 == 9, "digit tokens are contiguous");
_Static_assert(TOKEN_Z - TOKEN_A == 25, "letter tokens are contiguous");

#define INV CALC_SYM_INV

const char *KeyText_Insert(Token_t t)
{
    static const char *const digits[]  = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9"};
    static const char *const letters[] = {
        "A",
        "B",
        "C",
        "D",
        "E",
        "F",
        "G",
        "H",
        "I",
        "J",
        "K",
        "L",
        "M",
        "N",
        "O",
        "P",
        "Q",
        "R",
        "S",
        "T",
        "U",
        "V",
        "W",
        "X",
        "Y",
        "Z",
    };
    if (t >= TOKEN_0 && t <= TOKEN_9) return digits[t - TOKEN_0];
    if (t >= TOKEN_A && t <= TOKEN_Z) return letters[t - TOKEN_A];

    switch (t) {
    case TOKEN_DECIMAL: return ".";
    case TOKEN_ADD: return "+";
    case TOKEN_SUB: return "-";
    case TOKEN_NEG: return "-";      /* the engine tells negation from subtraction by position */
    case TOKEN_MULT: return "*";
    case TOKEN_DIV: return "/";
    case TOKEN_POWER: return "^";
    case TOKEN_SQUARE: return CALC_SYM_SQUARE;
    case TOKEN_X_INV: return CALC_SYM_INV;
    case TOKEN_L_PAR: return "(";
    case TOKEN_R_PAR: return ")";
    case TOKEN_EE: return CALC_SYM_EE;

    case TOKEN_SIN: return "sin ";
    case TOKEN_COS: return "cos ";
    case TOKEN_TAN: return "tan ";
    case TOKEN_ASIN: return "sin" INV " ";
    case TOKEN_ACOS: return "cos" INV " ";
    case TOKEN_ATAN: return "tan" INV " ";
    case TOKEN_LOG: return "log ";
    case TOKEN_LN: return "ln ";
    case TOKEN_TEN_X: return CALC_SYM_TEN "^";
    case TOKEN_E_X: return "e^";
    case TOKEN_SQRT: return "\xE2\x88\x9A";   /* √ */
    case TOKEN_ABS: return "abs ";

    case TOKEN_PI: return "\xCF\x80";       /* π */
    case TOKEN_THETA: return "\xCE\xB8";       /* θ */
    case TOKEN_ANS: return CALC_SYM_ANS;
    case TOKEN_MTRX_A: return "[A]";
    case TOKEN_MTRX_B: return "[B]";
    case TOKEN_MTRX_C: return "[C]";
    case TOKEN_LIST_X: return "{x}(";
    case TOKEN_LIST_Y: return "{y}(";

    case TOKEN_COMMA: return ",";
    case TOKEN_SPACE: return " ";
    case TOKEN_QUOTES: return "\"";
    case TOKEN_QSTN_M: return "?";
    default: return NULL;
    }
}

/* Every text a key or menu types as a group of characters, which is one
 * symbol on the TI-81: the cursor steps over each whole, DEL deletes it
 * whole and typing replaces it whole (guidebook p. 1-13). Each is written
 * so that no sequence of single keys types it (calc_engine.h), so the line
 * always knows a symbol from letters typed one by one. test_editors checks
 * every key and menu item against this list. Symbols of one character
 * (², ⁻¹, →, π, √ ...) need no entry; the statistics variables (Sx, Σx² ...)
 * come from the engine's list (token()). */
static const char *const k_tokens[] = {
    /* keys (KeyText_Insert) */
    "sin ",
    "cos ",
    "tan ",
    "sin" INV " ",
    "cos" INV " ",
    "tan" INV " ",
    "log ",
    "ln ",
    "e^",
    "abs ",
    "[A]",
    "[B]",
    "[C]",
    "{x}(",
    "{y}(",
    CALC_SYM_ANS,
    CALC_SYM_TEN "^",
    /* MATH: MATH, NUM, HYP, PRB */
    CALC_SYM_R_TO_P "(",
    CALC_SYM_P_TO_R "(",
    CALC_SYM_CBRT "(",
    "NDeriv(",
    "Round(",
    "IPart ",
    "FPart ",
    "Int ",
    "sinh ",
    "cosh ",
    "tanh ",
    "sinh" INV " ",
    "cosh" INV " ",
    "tanh" INV " ",
    "Rand",
    " nPr ",
    " nCr ",
    /* MATRX */
    "RowSwap(",
    "Row+(",
    "*Row(",
    "*Row+(",
    "det ",
    /* DRAW */
    "ClrDraw",
    "Line(",
    "PT-On(",
    "PT-Off(",
    "PT-Chg(",
    "DrawF ",
    "Shade(",
    /* Y-VARS */
    "Y\xE2\x82\x81",
    "Y\xE2\x82\x82",
    "Y\xE2\x82\x83",
    "Y\xE2\x82\x84",
    "X\xE2\x82\x81t",
    "Y\xE2\x82\x81t",
    "X\xE2\x82\x82t",
    "Y\xE2\x82\x82t",
    "X\xE2\x82\x83t",
    "Y\xE2\x82\x83t",
    /* Y-VARS ON / OFF */
    "All-On",
    "Y\xE2\x82\x81-On",
    "Y\xE2\x82\x82-On",
    "Y\xE2\x82\x83-On",
    "Y\xE2\x82\x84-On",
    "X\xE2\x82\x81t-On",
    "X\xE2\x82\x82t-On",
    "X\xE2\x82\x83t-On",
    "All-Off",
    "Y\xE2\x82\x81-Off",
    "Y\xE2\x82\x82-Off",
    "Y\xE2\x82\x83-Off",
    "Y\xE2\x82\x84-Off",
    "X\xE2\x82\x81t-Off",
    "X\xE2\x82\x82t-Off",
    "X\xE2\x82\x83t-Off",
    /* STAT: CALC, DRAW, DATA */
    "1-Var",
    "LinReg",
    "LnReg",
    "ExpReg",
    "PwrReg",
    "Hist",
    "Scatter",
    "xyLine",
    "ClrStat",
    "xSort",
    "ySort",
    /* PRGM: CTL, I/O, EXEC, MODE */
    "Lbl ",
    "Goto ",
    "If ",
    "IS>(",
    "DS<(",
    "Pause",
    "End",
    "Stop",
    "Disp ",
    "Input ",
    "DispHome",
    "DispGraph",
    "ClrHome",
    "Prgm",   /* a call: Prgm and its ID are one symbol (call_len) */
    "prgm",   /* the old call form, prgm<TITLE>, in programs saved before 2026-12-06 */
    "Norm",
    "Sci",
    "Eng",
    "Fix ",
    "Float",
    "Rad",
    "Deg",
    "Function",
    "Param",
    "Connected",
    "Dot",
    "Sequence",
    "Simul",
    "Grid Off",
    "Grid On",
    "Rect",
    "Polar",
    /* the lower-case names saved before 2026-12-06/07 (calc_parse.c still reads them) */
    "round(",
    "nDeriv(",
    "iPart ",
    "fPart ",
    "int ",
    "rand",
    "rowSwap(",
    "row+(",
    "*row(",
    "*row+(",
};

/* The i-th symbol: k_tokens, then the VARS variables (calc_engine.h). */
#define K_TOKEN_COUNT  (sizeof(k_tokens) / sizeof(k_tokens[0]))
#define K_SYMBOL_COUNT (K_TOKEN_COUNT + CALC_STAT_VAR_COUNT + CALC_SYS_VAR_COUNT)
static const char *token(size_t i)
{
    if (i < K_TOKEN_COUNT) return k_tokens[i];
    i -= K_TOKEN_COUNT;
    if (i < CALC_STAT_VAR_COUNT) return Calc_StatVarName((CalcStatVar_t)i);
    return Calc_SysVarName((CalcSysVar_t)(i - CALC_STAT_VAR_COUNT));
}

/* A program call, Prgm1 ... Prgmθ, is one symbol (guidebook p. 8-16): its
 * length if s starts with one, else 0. */
static size_t call_len(const char *s)
{
    if (strncmp(s, "Prgm", 4) != 0) return 0;
    char c = s[4];
    if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z')) return 5;
    if ((unsigned char)c == 0xCE && (unsigned char)s[5] == 0xB8) return 6;   /* θ */
    return 0;
}

uint8_t KeyText_TokenAt(const char *buf, uint8_t pos)
{
    size_t best = call_len(buf + pos);
    for (size_t i = 0; i < K_SYMBOL_COUNT; i++) {
        size_t n = strlen(token(i));
        if (n > best && strncmp(buf + pos, token(i), n) == 0) best = n;
    }
    return (uint8_t)best;
}

uint8_t KeyText_TokenBefore(const char *buf, uint8_t pos)
{
    size_t best = 0;
    for (size_t n = 5; n <= 6; n++)
        if (n <= pos && call_len(buf + pos - n) == n) best = n;
    for (size_t i = 0; i < K_SYMBOL_COUNT; i++) {
        size_t n = strlen(token(i));
        if (n > best && n <= pos && strncmp(buf + pos - n, token(i), n) == 0) best = n;
    }
    return (uint8_t)best;
}
