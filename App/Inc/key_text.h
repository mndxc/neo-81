/**
 * @file    key_text.h
 * @brief   The text each key inserts into an expression.
 *
 * One table for every editor (home screen, Y=, parametric Y=, program
 * editor), so a key always means the same thing to the maths engine.
 * Functions follow the TI-81: no opening parenthesis of their own
 * ("sin 45", "√5", guidebook p. 1-10), so ")" closes the bracket the user
 * opened.
 */
#ifndef KEY_TEXT_H
#define KEY_TEXT_H

#include <stdint.h>
#include "keypad_map.h"   /* Token_t */

/**
 * @brief  Text inserted by key token t, or NULL if t inserts nothing
 *         (menus, navigation, modifiers). X,T and STO are left to each
 *         editor: their meaning depends on the editor.
 */
const char *KeyText_Insert(Token_t t);

/**
 * @brief  Bytes in the symbol that starts at buf[pos] when it is one typed
 *         as a group of characters (sin, Disp, [A], Y₁, Ans ...), else 0.
 *         Each is written so no sequence of single keys types it
 *         (CALC_SYM_* in calc_engine.h): A, N, S typed stay letters.
 */
uint8_t KeyText_TokenAt(const char *buf, uint8_t pos);

/** @brief Bytes in such a symbol that ends just before buf[pos], else 0. */
uint8_t KeyText_TokenBefore(const char *buf, uint8_t pos);

#endif /* KEY_TEXT_H */
