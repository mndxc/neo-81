/**
 * @file    ui_graph_zoom.h
 * @brief   ZOOM menu screen: state, display, and token handler.

 */

#ifndef UI_GRAPH_ZOOM_H
#define UI_GRAPH_ZOOM_H

#include "app_common.h"
#include "lvgl.h"
#include <stdbool.h>

/*---------------------------------------------------------------------------
 * Screen show/hide API (caller holds Platform_LvglLock)
 *---------------------------------------------------------------------------*/
void Zoom_ShowScreen(void);
void Zoom_HideScreen(void);

/*---------------------------------------------------------------------------
 * Initialisation
 *---------------------------------------------------------------------------*/

/** Create all LVGL objects for the ZOOM menu screen.
 *  Called once from GraphUi_Init() during startup. */
void Zoom_Init(lv_obj_t *parent);

/*---------------------------------------------------------------------------
 * Display helpers
 *---------------------------------------------------------------------------*/

/** Redraw ZOOM item rows. */
void Zoom_UpdateDisplay(void);

/*---------------------------------------------------------------------------
 * State helpers
 *---------------------------------------------------------------------------*/

/** Reset ZOOM menu cursor/scroll to zero. Called from graph_ui.c nav helpers. */
void Zoom_Reset(void);

/*---------------------------------------------------------------------------
 * Token handler (called from Dispatch_Token dispatcher)
 *---------------------------------------------------------------------------*/

bool Zoom_HandleKey(Token_t t);

#endif /* UI_GRAPH_ZOOM_H */
