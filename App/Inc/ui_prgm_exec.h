/**
 * @file    ui_prgm_exec.h
 * @brief   PRGM EXEC sub-menu — state, LVGL init, display-update, and token handler.
 *
 * The EXEC sub-menu is the subroutine slot picker that appears when the user
 * presses PRGM→EXEC from inside the program editor.  It is the third tab of
 * the CTL/I/O/EXEC sub-menu set.
 *
 * Part of the calculator UI super-module.
 *
 * Consumers: ui_prgm.c (init, submenu tab-switch), calculator_core.c (dispatcher).
 */

#ifndef UI_PRGM_EXEC_H
#define UI_PRGM_EXEC_H

#include "app_common.h"

/*---------------------------------------------------------------------------
 * Public API
 *---------------------------------------------------------------------------*/

/** Creates all LVGL objects for the EXEC sub-menu screen (hidden at start). */
void PrgmExecMenu_Init(lv_obj_t *parent);

/**
 * @brief Unhide the EXEC screen, reset navigation state, and refresh the display.
 *        Called by PrgmUi_SwitchSubmenuTab(), already under Platform_LvglLock().
 */
void PrgmExecMenu_Show(void);

/** Hide the EXEC screen.  NULL-safe. */
void PrgmExecMenu_Hide(void);

/** Redraws EXEC sub-menu labels with current cursor highlight and slot names.
 *  Must be called under Platform_LvglLock(). */
void PrgmExecMenu_UpdateDisplay(void);

/** Token handler for MODE_PRGM_EXEC_MENU. Returns true to consume the token. */
bool PrgmExecMenu_HandleKey(Token_t t);

#endif /* UI_PRGM_EXEC_H */
