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

#include "keypad_map.h"   /* Token_t */

/**
 * @brief  Text inserted by key token t, or NULL if t inserts nothing
 *         (menus, navigation, modifiers). X,T and STO are left to each
 *         editor: their meaning depends on the editor.
 */
const char *KeyText_Insert(Token_t t);

#endif /* KEY_TEXT_H */
