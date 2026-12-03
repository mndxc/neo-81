/**
 * @file    mode_dispatcher.h
 * @brief   Token dispatch and FreeRTOS task entry point.
 *
 * Dispatch_Token() is the single entry point for all calculator token processing.
 * Dispatch_HardwareKey() translates raw key IDs to tokens and posts them to the
 * keypad queue.  StartCalcCoreTask() is the FreeRTOS task body.
 *
 * Navigation helpers (Ui_HideAllScreens, Ui_MenuOpen/close, Ui_MenuInsertText)
 * are also here — they are only called from mode handler modules
 * that already depend on this layer.
 */

#ifndef MODE_DISPATCHER_H
#define MODE_DISPATCHER_H

#include <stdint.h>
#include <stdbool.h>
#include "app_common.h"   /* CalcMode_t, Token_t */

/*
 * Primary dispatch entry point — processes one token.
 * Called by StartCalcCoreTask after dequeuing from keypadQueueHandle.
 */
void Dispatch_Token(Token_t t);

/*
 * Translates a hardware key ID into a token (applying modifier-mode layer
 * selection) and posts it to keypadQueueHandle.
 * Called from keypadTask (HW/Keypad layer).
 */
void Dispatch_HardwareKey(uint8_t key_id);

/*
 * FreeRTOS calculator core task body.
 * Waits for LVGL init, creates all screens, then loops on Dispatch_Token.
 */
/**
 * @brief Create every screen, connect the calculator context to the Y= and
 *        stat data, and load the saved state. Called once, after lv_init(),
 *        before the first token.
 */
void App_UiInit(void);

/*
 * Hides every graph editor, menu overlay, and the graph canvas.
 * Must be called inside Platform_LvglLock().
 */
void Ui_HideAllScreens(void);

/*
 * Opens a menu (MATH, TEST, MATRIX, PRGM, STAT, DRAW, VARS, Y-VARS).
 * Hides all current screens first.  return_to: mode to restore on close.
 */
void Ui_MenuOpen(Token_t menu_token, CalcMode_t return_to);

/*
 * Closes a menu and restores the calling screen.
 * Returns the restored CalcMode_t.
 */
CalcMode_t Ui_MenuClose(Token_t menu_token);

/*
 * Inserts a string into the appropriate context:
 * PRGM editor, Y= editor, or normal expression buffer.
 * Updates *ret_mode to MODE_NORMAL on exit.
 */
void Ui_MenuInsertText(const char *ins, CalcMode_t *ret_mode);

/*
 * Validates that every CalcMode_t value is covered by the routing table
 * (test_mode_topology.c). Prints each problem; true when there are none.
 */
bool ModeTopology_Validate(void);

#endif /* MODE_DISPATCHER_H */
