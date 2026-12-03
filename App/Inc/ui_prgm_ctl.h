/**
 * @file    ui_prgm_ctl.h
 * @brief   PRGM CTL sub-menu — state, LVGL init, display-update, and token handler.
 *
 * Part of the calculator UI super-module.
 *
 * Consumers: ui_prgm.c (init, submenu tab-switch), calculator_core.c (dispatcher).
 */

#ifndef UI_PRGM_CTL_H
#define UI_PRGM_CTL_H

#include "app_common.h"

/*---------------------------------------------------------------------------
 * Public API
 *---------------------------------------------------------------------------*/

/** Creates all LVGL objects for the CTL sub-menu screen (hidden at start). */
void PrgmCtl_Init(lv_obj_t *parent);

/**
 * @brief Unhide the CTL screen, reset navigation state, and refresh the display.
 *        Called by PrgmUi_SwitchSubmenuTab() and the TOKEN_PRGM handler in
 *        PrgmUi_HandleEditorKey(), already under Platform_LvglLock().
 */
void PrgmCtl_Show(void);

/** Hide the CTL screen.  NULL-safe. */
void PrgmCtl_Hide(void);

/** Redraws CTL sub-menu labels with current cursor highlight.
 *  Must be called under Platform_LvglLock(). */
void PrgmCtl_UpdateDisplay(void);

/** Token handler for MODE_PRGM_CTL_MENU. Returns true to consume the token. */
bool PrgmCtl_HandleKey(Token_t t);

#endif /* UI_PRGM_CTL_H */
