/**
 * @file    ui_matrix.h
 * @brief   Matrix Editor and Menu UI initialization and logic.
 */

#ifndef APP_UI_MATRIX_H
#define APP_UI_MATRIX_H

#include "app_common.h"
#include "menu_state.h"

/* Screen show/hide/visibility API (caller holds Platform_LvglLock) */
void Matrix_ShowMenuScreen(void);
void Matrix_HideMenuScreen(void);
void Matrix_ShowEditScreen(void);
void Matrix_HideEditScreen(void);
/** Returns true if the matrix edit screen is not hidden (NULL-safe). */
bool Matrix_IsEditScreenVisible(void);

/* UI Initialization */
void Matrix_Init(void);

/* UI Display Updates */
void Matrix_UpdateDisplay(void);
void Matrix_UpdateEditDisplay(void);
void Matrix_UpdateEditCursor(void);

/* Open / close helpers (called from Ui_MenuOpen / Ui_MenuClose in calculator_core.c) */
void       Matrix_MenuOpen(CalcMode_t return_to);
CalcMode_t Matrix_MenuClose(void);

/* Token Handlers */
bool Matrix_HandleKey(Token_t t);
bool Matrix_HandleEditKey(Token_t t);

#endif /* APP_UI_MATRIX_H */
