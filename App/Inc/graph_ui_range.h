/**
 * @file    graph_ui_range.h
 * @brief   RANGE field editor and ZOOM FACTORS editor screens.
 *
 * Part of the calculator UI super-module.
 */

#ifndef APP_GRAPH_UI_RANGE_H
#define APP_GRAPH_UI_RANGE_H

#include "app_common.h"
#include "lvgl.h"
#include <stdbool.h>

/*---------------------------------------------------------------------------
 * Screen show/hide/visibility API (caller holds Platform_LvglLock)
 *---------------------------------------------------------------------------*/
void Graph_ShowRangeScreen(void);
void Graph_HideRangeScreen(void);
/** Returns true if the RANGE screen is not hidden (NULL-safe). */
bool Graph_IsRangeScreenVisible(void);

void Graph_ShowZoomFactorsScreen(void);
void Graph_HideZoomFactorsScreen(void);
/** Returns true if the ZOOM FACTORS screen is not hidden (NULL-safe). */
bool Graph_IsZoomFactorsScreenVisible(void);

/*---------------------------------------------------------------------------
 * Initialisation
 *---------------------------------------------------------------------------*/

/** Create all LVGL objects for the RANGE and ZOOM FACTORS screens.
 *  Called once from GraphUi_Init() during startup. */
void Range_Init(lv_obj_t *parent);

/*---------------------------------------------------------------------------
 * Nav entry points — called with Platform_LvglLock() already held
 *---------------------------------------------------------------------------*/

/**
 * @brief Enter the RANGE screen (called from Ui_NavTo while Platform_LvglLock held).
 *
 * Syncs names to param/func mode, resets editor state, loads first field,
 * shows the screen, and positions the cursor.
 */
void Range_Enter(void);

/**
 * @brief Enter the ZOOM FACTORS screen (called from zoom_enter_factors
 *        while Platform_LvglLock held).
 *
 * Resets editor state, loads first field, shows the screen, and positions
 * the cursor.
 */
void ZoomFactors_Enter(void);

/*---------------------------------------------------------------------------
 * Display helpers — called from cursor_timer_cb and calculator_core.c
 *---------------------------------------------------------------------------*/

/** Reposition RANGE cursor box over the active field.
 *  Called by cursor_timer_cb — must NOT call Platform_LvglLock(). */
void Range_UpdateCursor(void);

/** Redraw all RANGE field labels from graph_state. */
void Range_UpdateDisplay(void);

/** Reposition ZOOM FACTORS cursor box.
 *  Called by cursor_timer_cb — must NOT call Platform_LvglLock(). */
void ZoomFactors_UpdateCursor(void);

/** Redraw ZOOM FACTORS labels from state. */
void ZoomFactors_UpdateDisplay(void);

/*---------------------------------------------------------------------------
 * Persist accessors — s_zf is private to graph_ui_range.c
 *---------------------------------------------------------------------------*/

double ZoomFactors_GetX(void);
double ZoomFactors_GetY(void);
void   ZoomFactors_Set(double x_fact, double y_fact);

/*---------------------------------------------------------------------------
 * Token handlers (called from Dispatch_Token dispatcher)
 *---------------------------------------------------------------------------*/

bool Range_HandleKey(Token_t t);
bool ZoomFactors_HandleKey(Token_t t);

#endif /* APP_GRAPH_UI_RANGE_H */
