/**
 * @file    ui_input.h
 * @brief   Home-screen key handling: typing an expression.
 *
 * Part of the UI super-module. The expression itself is in expr_editor.h.
 */

#ifndef UI_INPUT_H
#define UI_INPUT_H

#include "app_common.h"

/**
 * @brief Dispatch all token types that apply in normal calculator mode.
 *        Routes digit/op/function keys, navigation, CLEAR, STO, graph nav,
 *        and menu-open tokens.
 */
void Input_HandleKey(Token_t t);

#endif /* UI_INPUT_H */
