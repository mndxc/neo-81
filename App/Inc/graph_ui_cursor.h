/**
 * @file    graph_ui_cursor.h
 * @brief   Trace and free-cursor mode handlers for the graph canvas.
 *
 * These two state machines share no mutable state
 * with the Y= editor or the other canvas-mode handlers (ZBox, ZOOM cursor,
 * DRAW cursor) that remain in graph_ui.c.
 *
 * Callers that already include graph_ui.h receive these declarations
 * automatically via the #include "graph_ui_cursor.h" in that header.
 */

#ifndef GRAPH_UI_CURSOR_H
#define GRAPH_UI_CURSOR_H

#include "app_common.h"
#include <stdbool.h>

/*---------------------------------------------------------------------------
 * PRGM graph-exploration callback types
 * (used by Graph_StartPrgmInput declared below; re-exported through graph_ui.h)
 *---------------------------------------------------------------------------*/
typedef void (*GraphFreeCursorEnterCb_t)(double x, double y);
typedef void (*GraphFreeCursorAbortCb_t)(void);

/**
 * @brief Called by prgm_exec.c when a program executes Input with no argument.
 *        Registers on_enter / on_abort callbacks and enters MODE_GRAPH_FREE_CURSOR.
 *
 * on_enter(x, y) — ENTER pressed: store coordinates and resume the program.
 * on_abort()     — CLEAR pressed: abort the program and return to normal mode.
 */
void Graph_StartPrgmInput(GraphFreeCursorEnterCb_t on_enter,
                          GraphFreeCursorAbortCb_t on_abort);

/**
 * @brief The graph without the free-moving cursor or its coordinates (GRAPH,
 *        ENTER: guidebook p. 3-9). The next arrow key shows the cursor again,
 *        from the middle of the window if @p recentre, else where it was.
 *
 * Must be called under Platform_LvglLock(). Ui_NavTo() calls it on entering
 * MODE_GRAPH_FREE_CURSOR, so the blink timer stays inside this module.
 */
void GraphCursor_Hide(bool recentre);

/**
 * @brief Where TRACE begins (p. 3-10, 4-5): the plotted point nearest the
 *        middle X of the screen, or the T point nearest the middle T.
 */
double GraphCursor_TraceMiddle(void);

/*---------------------------------------------------------------------------
 * Token handlers (called from Dispatch_Token dispatcher via graph_ui.h)
 *---------------------------------------------------------------------------*/
bool Trace_HandleKey(Token_t t);
bool FreeCursor_HandleKey(Token_t t);

#endif /* GRAPH_UI_CURSOR_H */
