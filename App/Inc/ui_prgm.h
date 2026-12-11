/**
 * @file ui_prgm.h
 * @brief Program (PRGM) slot browser, new-name entry, and output adapter.
 *
 * Handles PRGM menu UI (EXEC/EDIT/ERASE tabs, 37 slots), name-entry screen,
 * and the PrgmOutput_t hardware adapter.  The line editor is in prgm_editor.h.
 *
 * Implementation status (as of 2026-05-07):
 *   - UI (menus, editor, CTL/I/O sub-menus): fully implemented.
 *   - Executor (prgm_exec.c): fully implemented.
 *   - All commands implemented. Remaining: hardware validation (P10).
 *     Command reference: docs/PRGM_COMMANDS.md
 */
#ifndef UI_PRGM_H
#define UI_PRGM_H

#include "app_common.h"
#include "lvgl.h"
#include "prgm_exec.h"
#include <stdint.h>
#include <stdbool.h>

bool Prgm_IsEditorScreenVisible(void);
bool Prgm_IsNewScreenVisible(void);

/* Helpers used by the slot browser, sub-menus, and execution engine */
bool PrgmUi_SlotIsUsed(uint8_t slot);

void PrgmUi_Init(void);
void PrgmUi_HideScreens(void);

bool PrgmUi_HandleMenuKey(Token_t t);
bool PrgmUi_HandleNameKey(Token_t t);
bool PrgmUi_HandleEditorKey(Token_t t);
bool PrgmUi_HandleRunningKey(Token_t t);

/* Sub-menu shared helpers — called by ui_prgm_ctl.c, ui_prgm_io.c,
 * ui_prgm_exec.c, ui_prgm_mode.c.  Defined in ui_prgm.c. */
void PrgmUi_ReturnToEditor(lv_obj_t *hide_screen);
void PrgmUi_SwitchSubmenuTab(lv_obj_t *hide_screen, CalcMode_t to_mode);

/* From Ui_MenuOpen() only, which holds Platform_LvglLock(). */
void       PrgmUi_MenuOpen(CalcMode_t return_to);
CalcMode_t PrgmUi_MenuClose(void);
void       PrgmUi_UpdateNameCursor(void);
void       PrgmUi_UpdateDisplay(void);
void       PrgmUi_UpdateNameDisplay(void);

#endif
