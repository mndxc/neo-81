/**
 * @file    key_names.h
 * @brief   TI-81 keys by the name printed on them, for scripts and tests.
 *
 * A name is the key's unshifted label: "0"-"9", ".", "(-)", "+", "-", "*",
 * "/", "^", "(", ")", "x^2", "x^-1", "SIN", "COS", "TAN", "LOG", "LN",
 * "EE", "STO", "ENTER", "CLEAR", "DEL", "INS", "2nd", "ALPHA", "X|T",
 * "MATH", "MATRX", "PRGM", "VARS", "MODE", "Y=", "RANGE", "ZOOM",
 * "TRACE", "GRAPH", "UP", "DOWN", "LEFT", "RIGHT". Shifted functions are
 * two presses, as on the calculator: "2nd x^2" is √.
 */
#ifndef KEY_NAMES_H
#define KEY_NAMES_H

#include <stdbool.h>
#include <stdint.h>

/** The key ID (for Dispatch_HardwareKey) of the key named @p name, or 0. */
uint8_t KeyNames_Find(const char *name);

/**
 * Press each space-separated key in @p keys through Dispatch_HardwareKey(),
 * calling @p after (if not NULL) after each one.
 * @return NULL, or the first name that is not a key.
 */
const char *KeyNames_PressAll(const char *keys, void (*after)(void));

#endif /* KEY_NAMES_H */
