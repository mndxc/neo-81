/**
 * @file    ui_error.h
 * @brief   TI-81 error overlay screen.
 *
 * Screen layout (guidebook pp. 1-26, B-4):
 *   ERROR nn type           (e.g. "ERROR 06 SYNTAX")
 *   1:Goto Error
 *   2:Quit
 *
 * Pressing 1 restores the faulting expression in the editor with the cursor
 * at the byte offset of the fault.  Pressing 2 or CLEAR dismisses the screen
 * and returns to a clean home screen.
 *
 * Spec: TI-81 guidebook pp. 1-26 to 1-27.
 */

#ifndef UI_ERROR_H
#define UI_ERROR_H

#include "lvgl.h"
#include "app_common.h"
#include "keypad_map.h"
#include "calc_engine.h"

void Error_ShowScreen(void);
void Error_HideScreen(void);
bool Error_IsVisible(void);

/** The error screen's "ERROR nn type" line (for tests). */
const char *Error_GetText(void);

void Error_Init(void);

/**
 * @brief Opens the error overlay for a fault that originated from an expression.
 *
 * @param err     Error code returned by Calc_Evaluate().
 * @param expr    The expression string that produced the error.
 * @param offset  Byte offset within @p expr where the fault was detected (0 if unknown).
 * @param can_goto  True if "1:Goto Error" should be offered.  Pass false for
 *                  errors where re-entering the editor makes no sense (RANGE/ZOOM).
 */
void Error_Open(CalcError_t err, const char *expr, uint16_t offset, bool can_goto);

/**
 * @brief Opens the error overlay for a program stopped by an error, or by ON
 *        (ERROR 13). "1:Goto Error" opens the program editor at @p line of
 *        program @p slot, the cursor at byte @p offset (guidebook p. 8-7).
 */
void Error_OpenProgram(CalcError_t err, uint8_t slot, uint16_t line, uint16_t offset);

/**
 * @brief Opens the error overlay for an error found outside the Home screen's
 *        entry line: "1:Goto Error" hides the overlay and calls @p go, which
 *        opens the screen where the error is. NULL: no Goto.
 */
void Error_OpenGoto(CalcError_t err, void (*go)(void));

/** Token handler for MODE_ERROR_SCREEN.  Returns true to consume the token. */
bool Error_HandleKey(Token_t t);

#endif /* UI_ERROR_H */
