/**
 * @file    ui_param_yeq.h
 * @brief   Parametric Y= editor screen (X₁t/Y₁t … X₃t/Y₃t).
 *
 * Part of the calculator UI super-module.
 */
#ifndef APP_UI_PARAM_YEQ_H
#define APP_UI_PARAM_YEQ_H

#include "app_common.h"
#include "lvgl.h"
#include <stdbool.h>

/** Number of parametric Y= rows (X₁t,Y₁t,X₂t,Y₂t,X₃t,Y₃t). */
#define PARAM_YEQ_ROW_COUNT 6

/*---------------------------------------------------------------------------
 * Screen show/hide API (caller holds Platform_LvglLock)
 *---------------------------------------------------------------------------*/
void ParamYeq_ShowScreen(void);
void ParamYeq_HideScreen(void);

/** Create all LVGL objects for the parametric Y= screen. Called once from
 *  GraphUi_Init() during startup. */
void ParamYeq_Init(lv_obj_t *parent);

/**
 * @brief Enter the parametric Y= screen (called from Ui_NavTo while Platform_LvglLock held).
 *
 * Resets editor state, syncs labels from graph_state, and positions the cursor.
 * Must be called with Platform_LvglLock() already acquired.
 */
void ParamYeq_Enter(void);

/** Reposition the cursor box over the active equation row.
 *  Called by cursor_timer_cb (lock already held) and from handler logic. */
void ParamYeq_UpdateCursor(void);

/** Open the parametric Y= editor on @p row (0 = X1t, 1 = Y1t, 2 = X2t...),
 *  the cursor at byte @p offset of its text: Goto Error. */
void ParamYeq_OpenAt(uint8_t row, uint16_t offset);

/** Insert @p ins at the cursor of the component being edited and show the
 *  screen again: a menu item chosen from the parametric Y= screen. */
void ParamYeq_Insert(const char *ins);

/** Token handler for MODE_GRAPH_PARAM_YEQ. */
bool ParamYeq_HandleKey(Token_t t);

#endif /* APP_UI_PARAM_YEQ_H */
