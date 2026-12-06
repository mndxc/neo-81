/**
 * @file    graph_ui.h
 * @brief   Graph screen UI handlers and helpers (Y=, TRACE, ZBox).
 *
 * RANGE and ZOOM FACTORS screens are in graph_ui_range.h / graph_ui_range.c.
 * ZOOM menu is in ui_graph_zoom.h / ui_graph_zoom.c.
 */

#ifndef APP_GRAPH_UI_H
#define APP_GRAPH_UI_H

#include "app_common.h"
#include "ui_param_yeq.h"
#include "graph_ui_cursor.h"
#include "line_edit.h"
#include "lvgl.h"
#include <stdbool.h>

/*---------------------------------------------------------------------------
 * Screen show/hide/visibility API (caller holds Platform_LvglLock)
 *---------------------------------------------------------------------------*/
void Graph_ShowYeqScreen(void);
void Graph_HideYeqScreen(void);
/** Returns true if the Y= screen is not hidden (NULL-safe). */
bool Graph_IsYeqScreenVisible(void);

/*---------------------------------------------------------------------------
 * Initialisation
 *---------------------------------------------------------------------------*/
/** Create all graph-screen LVGL objects. Called once from StartCalcCoreTask. */
void GraphUi_Init(void);

/*---------------------------------------------------------------------------
 * Helpers called from calculator_core.c
 *---------------------------------------------------------------------------*/
/** Reflow Y= equation rows after text change. Called by Ui_MenuInsertText. */
void Yeq_ReflowRows(void);

/** Reposition Y= cursor box over the insertion point. Called by cursor_timer_cb. */
void Yeq_UpdateCursor(void);

/**
 * Insert @p ins into the active Y= equation at the current cursor position,
 * then restore the Y= screen. Called by math_menu_insert, test_menu_insert,
 * and Ui_MenuInsertText in calculator_core.c when return_mode == MODE_GRAPH_YEQ.
 */
void Yeq_Insert(const char *ins);

/**
 * One editing key in a Y= or parametric Y= equation: the shared line editor
 * (Calc_EditKey) plus the = sign before the equation. LEFT from the start
 * moves onto the = sign (*on_equal); there only RIGHT (back to the start),
 * INS and CLEAR do anything (p. 3-4, 3-5). A function may use matrix
 * elements (p. 3-4). @p x_t: what X|T types, "X" or "T".
 */
LineEditResult_t Yeq_EditLine(char *eq, uint8_t *cursor, bool *on_equal, Token_t t, const char *x_t);

/** Sync all Y= equation labels from graph_state. Replaces direct ui_lbl_yeq_eq[] access. */
void Yeq_SyncLabels(void);

/** Open the Y= editor on function @p row (0 = Y1), the cursor at byte
 *  @p offset of its text (at its end if past it): Goto Error. */
void Yeq_OpenAt(uint8_t row, uint16_t offset);

/** If graphing stopped on an error since the last call (Graph_TakePlotError),
 *  show it: the error screen, whose Goto opens the function in error, or none
 *  for RANGE. Called by the dispatcher after every key, as whichever key drew
 *  the graph may have set its own screen first. */
void Graph_ShowPlotError(void);

/*---------------------------------------------------------------------------
 * ZBox and zoom cursor-pick entry — defined in graph_ui.c; called from ui_graph_zoom.c
 *---------------------------------------------------------------------------*/
void Zoom_EnterBox(void);

/** Enter single-point cursor-pick mode for Zoom In (op=1), Zoom Out (op=2), or Integer (op=3).
 *  Shows the graph canvas with a crosshair cursor; ENTER commits the zoom centred on the
 *  picked point (ENTER again re-zooms at the same pixel). Arrow keys move the cursor. */
void Zoom_EnterCursorPick(uint8_t op);

/*---------------------------------------------------------------------------
 * DRAW cursor-pick entry — defined in graph_ui.c; called from ui_draw.c
 *---------------------------------------------------------------------------*/
/** Enter interactive cursor-pick mode for an on-graph DRAW operation.
 *  op: 2=Line(, 3=PT-On(, 4=PT-Off(, 5=PT-Chg(
 *  Line( requires two ENTER picks (start → end); PT ops require one ENTER per point.
 *  Press GRAPH to exit back to free-cursor mode. */
void Draw_EnterCursorPick(uint8_t op);

/*---------------------------------------------------------------------------
 * Token handler functions (called from Dispatch_Token dispatcher)
 * Note: Trace_HandleKey, FreeCursor_HandleKey, Graph_StartPrgmInput,
 * and the GraphFreeCursor*Cb_t typedefs are re-exported via graph_ui_cursor.h.
 *---------------------------------------------------------------------------*/
bool Yeq_HandleKey(Token_t t);
/* Zoom_HandleKey declared in ui_graph_zoom.h */
bool ZBox_HandleKey(Token_t t);
bool ZoomCursor_HandleKey(Token_t t);
bool DrawCursor_HandleKey(Token_t t);

#endif /* APP_GRAPH_UI_H */
