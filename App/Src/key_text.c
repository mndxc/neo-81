/**
 * @file    key_text.c
 * @brief   The text each key inserts into an expression (see key_text.h).
 */
#include "key_text.h"
#include <stddef.h>

_Static_assert(TOKEN_9 - TOKEN_0 == 9, "digit tokens are contiguous");
_Static_assert(TOKEN_Z - TOKEN_A == 25, "letter tokens are contiguous");

#define INV "\xEE\x80\x81"   /* ⁻¹ (U+E001, a private-use glyph in the display font) */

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
    case TOKEN_SQUARE: return "^2";
    case TOKEN_X_INV: return "^-1";
    case TOKEN_L_PAR: return "(";
    case TOKEN_R_PAR: return ")";
    case TOKEN_EE: return "*10^";   /* see docs/DEVIATIONS.md */

    case TOKEN_SIN: return "sin ";
    case TOKEN_COS: return "cos ";
    case TOKEN_TAN: return "tan ";
    case TOKEN_ASIN: return "sin" INV " ";
    case TOKEN_ACOS: return "cos" INV " ";
    case TOKEN_ATAN: return "tan" INV " ";
    case TOKEN_LOG: return "log ";
    case TOKEN_LN: return "ln ";
    case TOKEN_TEN_X: return "10^";
    case TOKEN_E_X: return "e^";
    case TOKEN_SQRT: return "\xE2\x88\x9A";   /* √ */
    case TOKEN_ABS: return "abs ";

    case TOKEN_PI: return "\xCF\x80";       /* π */
    case TOKEN_THETA: return "\xCE\xB8";       /* θ */
    case TOKEN_ANS: return "ANS";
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
