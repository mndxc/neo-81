/**
 * @file    ui_shared.h
 * @brief   Lightweight shared UI constants and utility declarations.
 *
 * Shared UI constants, utility declarations, and cursor-rendering helpers for
 * all calculator UI modules.  Replaces the former calc_internal.h re-export
 * umbrella — each module now includes this header directly together with
 * whatever targeted headers it needs (calculator_core.h, calc_history.h, etc.).
 */

#ifndef APP_UI_SHARED_H
#define APP_UI_SHARED_H

#include "app_common.h"  /* CalcMode_t, Token_t, uint8_t … */
#include "lvgl.h"
#include "platform.h"   /* Platform_LvglLock / Unlock */

/* Fonts */
extern const lv_font_t jetbrains_mono_24;
extern const lv_font_t jetbrains_mono_20;

/* Layout constants */
#define MENU_VISIBLE_ROWS   7
#define DISPLAY_W           320
#define DISPLAY_H           240
#define DISP_ROW_COUNT      8
#define DISP_ROW_H          30
#define CURSOR_BLINK_MS     530

/* LVGL mutex wrappers */

/* Screen creation */
lv_obj_t *Ui_CreateScreen(lv_obj_t *parent);

/* Navigation */
void Ui_HideAllScreens(void);
void Ui_NavTo(CalcMode_t target);

/* Display refresh */
void Ui_UpdateCalculatorDisplay(void);
void Ui_UpdateStatusBar(void);

/* Menu lifecycle */
CalcMode_t Ui_MenuClose(Token_t menu_token);
void       Ui_MenuOpen(Token_t menu_token, CalcMode_t return_to);
void       Ui_MenuInsertText(const char *ins, CalcMode_t *ret_mode);

/* Cursor rendering — shared across all expression-editor screens */
void Ui_CreateCursorBox(lv_obj_t *parent, bool start_hidden,
                       lv_obj_t **out_box, lv_obj_t **out_inner);
void Ui_RenderCursor(lv_obj_t *box, lv_obj_t *inner, lv_obj_t *parent_label,
                   uint32_t glyph_pos, bool visible, CalcMode_t mode, bool insert);

#endif /* APP_UI_SHARED_H */
