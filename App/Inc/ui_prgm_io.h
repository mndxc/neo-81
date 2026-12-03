/**
 * @file    ui_prgm_io.h
 * @brief   PRGM I/O sub-menu — state, LVGL init, display-update, and token handler.
 *
 * Part of the calculator UI super-module.
 *
 * Consumers: ui_prgm.c (init, submenu tab-switch), calculator_core.c (dispatcher).
 */

#ifndef UI_PRGM_IO_H
#define UI_PRGM_IO_H

#include "app_common.h"

/*---------------------------------------------------------------------------
 * Public API
 *---------------------------------------------------------------------------*/

/** Creates all LVGL objects for the I/O sub-menu screen (hidden at start). */
void PrgmIo_Init(lv_obj_t *parent);

/**
 * @brief Unhide the I/O screen, reset navigation state, and refresh the display.
 *        Called by PrgmUi_SwitchSubmenuTab(), already under Platform_LvglLock().
 */
void PrgmIo_Show(void);

/** Hide the I/O screen.  NULL-safe. */
void PrgmIo_Hide(void);

/** Redraws I/O sub-menu labels with current cursor highlight.
 *  Must be called under Platform_LvglLock(). */
void PrgmIo_UpdateDisplay(void);

/** Token handler for MODE_PRGM_IO_MENU. Returns true to consume the token. */
bool PrgmIo_HandleKey(Token_t t);

#endif /* UI_PRGM_IO_H */
