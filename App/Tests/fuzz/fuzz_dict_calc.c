/* Seeds and dictionary for fuzz_calc. The first byte of each input picks
 * the modes (bit 0: ANS is the matrix [A]; bit 1: Degree). */
#include <stddef.h>
#include "calc_engine.h"   /* CALC_SYM_* */

const char *const k_fuzz_seeds[] = {
    "\0"
    "3.76/(" CALC_SYM_NEG "7.9+\xE2\x88\x9A"
    "5)+2log 45",
    "\2"
    "sin 45\xC2\xB0+cos(\xCF\x80/2)r",
    "\0"
    "nDeriv(X^2,X,3)",
    "\1"
    "T^2-3T",
    "\0"
    "[A]*[B]T",
    "\0"
    "det [A]",
    "\0"
    "round(" CALC_SYM_NEG "23.45,1)",
    "\0"
    "R▶P(3,4)",
    "\0"
    "5 nCr 2",
    "\0"
    "69!",
    "\0"
    "10^99*10",
    "\0"
    "1" CALC_SYM_EE CALC_SYM_NEG "99/1" CALC_SYM_EE "10",
    "\0"
    "((((((((((1",
    "\0"
    "2+3→A",
    "\0"
    "7→[B](2,3)",
    "\0"
    "[A]→[C]",
    "\1"
    "Ans*2→[A]",
    NULL,
};

const char *const k_fuzz_dict[] = {
    "0",
    "1",
    "2",
    "9",
    ".",
    "E",
    "-",
    CALC_SYM_NEG,
    "+",
    "*",
    "/",
    "^",
    "(",
    ")",
    ",",
    "!",
    "\xC2\xB0",
    "r",
    "=",
    "<",
    "\xE2\x89\xA0",
    "\xE2\x89\xA4",
    "sin ",
    "cos ",
    "tan ",
    "sin\xEE\x80\x81 ",
    "log ",
    "ln ",
    "abs ",
    "\xE2\x88\x9A",
    CALC_SYM_CBRT,
    "e^",
    CALC_SYM_TEN "^",
    CALC_SYM_SQUARE,
    CALC_SYM_CUBE,
    CALC_SYM_INV,
    CALC_SYM_EE,
    "\xCF\x80",
    "\xCE\xB8",
    "Ans",
    "X",
    "T",
    "A",
    "Z",
    "[A]",
    "[B]",
    "[C]",
    "[A](1,1)",
    "det ",
    "rowSwap(",
    "row+(",
    "*row(",
    "*row+(",
    "nDeriv(",
    "round(",
    "iPart ",
    "fPart ",
    "int ",
    "sinh ",
    "asinh ",
    "R▶P(",
    "P▶R(",
    "{x}(",
    "{y}(",
    " nPr ",
    " nCr ",
    "rand",
    "Y\xE2\x82\x81",
    "Y\xE2\x82\x84",
    "1" CALC_SYM_EE "99",
    "1" CALC_SYM_EE CALC_SYM_NEG "99",
    "99999999999",
    "→",
    "→A",
    "→\xCE\xB8",
    "→[A]",
    "→[B](",
    "→{x}(",
    NULL,
};
