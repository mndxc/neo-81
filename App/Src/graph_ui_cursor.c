/**
 * @file    graph_ui_cursor.c
 * @brief   Trace and free-cursor mode state machines for the graph canvas.
 *
 * Neither Trace_HandleKey() nor
 * FreeCursor_HandleKey() shares mutable state with the Y= editor or the
 * other six canvas-mode handlers (ZBox, ZOOM cursor, DRAW cursor).
 *
 * All LVGL calls are made under Platform_LvglLock()/Platform_LvglUnlock() except
 * free_cursor_blink_cb(), which runs inside lv_timer_handler and must not
 * call Platform_LvglLock() (the mutex is already held by the LVGL task).
 */

#include "graph_ui_cursor.h"
#include "graph_ui.h"
#include "ui_shared.h"
#include "ui_cursor.h"
#include "graph.h"
#include "graph_draw.h"
#include "ui_graph_zoom.h"
#include "calc_engine.h"
#include "calculator_core.h"
#include "lvgl.h"
#include <string.h>

/*---------------------------------------------------------------------------
 * Module-private state
 *---------------------------------------------------------------------------*/

static UICursor_t               s_free_cursor;
static GraphFreeCursorEnterCb_t s_prgm_enter_cb = NULL;
static GraphFreeCursorAbortCb_t s_prgm_abort_cb = NULL;

/*---------------------------------------------------------------------------
 * Internal helpers
 *---------------------------------------------------------------------------*/

/* Runs inside lv_task_handler — must NOT call Platform_LvglLock(). */
static void free_cursor_blink_cb(lv_timer_t *t)
{
    (void)t;
    const FreeCursorState_t *fc      = Graph_GetFreeCursorState();
    bool                     visible = !fc->cursor_visible;
    Graph_SetFreeCursorVisible(visible);
    s_free_cursor.visible = visible;
    if (visible)
        Graph_DrawFreeCursor(fc->x_math, fc->y_math);
    else
        Graph_EraseFreeCursor();
}

/* Called under Platform_LvglLock(). Stops the blink timer and removes cursor pixels. */
static void free_cursor_stop(void)
{
    UICursor_Stop(&s_free_cursor);
    Graph_EraseFreeCursor();
}

/*---------------------------------------------------------------------------
 * Public API
 *---------------------------------------------------------------------------*/

void GraphCursor_Hide(bool recentre)
{
    const GraphState_t *gs = Graph_GetState();
    UICursor_Stop(&s_free_cursor);
    Graph_SetFreeCursorVisible(false);
    if (recentre) Graph_SetFreeCursorPos((gs->x_min + gs->x_max) * 0.5, (gs->y_min + gs->y_max) * 0.5);
    Graph_ClearTrace();
    Graph_Render();
}

void Graph_StartPrgmInput(GraphFreeCursorEnterCb_t on_enter,
                          GraphFreeCursorAbortCb_t on_abort)
{
    s_prgm_enter_cb = on_enter;
    s_prgm_abort_cb = on_abort;
    Ui_NavTo(MODE_GRAPH_FREE_CURSOR);
}

/*---------------------------------------------------------------------------
 * Trace_HandleKey
 *---------------------------------------------------------------------------*/

/* Graph keys that leave TRACE or the free cursor for another graph screen,
 * or DRAW, whose Line( and PT- items then draw at a cursor on this graph
 * (guidebook p. 5-2). @p stop clears this screen's cursor first. Returns
 * false for other keys. */
static bool graph_nav_key(Token_t t, void (*stop)(void))
{
    const GraphState_t *gs = Graph_GetState();
    CalcMode_t          to;
    if (t == TOKEN_DRAW) {
        Platform_LvglLock();
        stop();
        Platform_LvglUnlock();
        Ui_MenuOpen(TOKEN_DRAW, Calc_GetMode());
        return true;
    }
    switch (t) {
    case TOKEN_Y_EQUALS: to = gs->param_mode ? MODE_GRAPH_PARAM_YEQ : MODE_GRAPH_YEQ; break;
    case TOKEN_RANGE: to = MODE_GRAPH_RANGE; break;
    case TOKEN_ZOOM: to = MODE_GRAPH_ZOOM; break;
    case TOKEN_GRAPH: to = MODE_GRAPH_FREE_CURSOR; break;
    default: return false;
    }
    Platform_LvglLock();
    stop();
    Platform_LvglUnlock();
    if (to == MODE_GRAPH_ZOOM) Zoom_Reset();
    Ui_NavTo(to);
    return true;
}

static void trace_stop(void) { Graph_ClearTrace(); }

/* The next function with something to trace, from the current one in
 * direction @p dir (+1 DOWN, -1 UP), wrapping; the current one if none. */
static uint8_t trace_next_eq(int dir)
{
    const GraphState_t *gs  = Graph_GetState();
    int                 n   = gs->param_mode ? GRAPH_NUM_PARAM : GRAPH_NUM_EQ;
    int                 cur = Graph_GetTraceState()->eq_idx;
    for (int i = 1; i <= n; i++) {
        int  idx    = ((cur + dir * i) % n + n) % n;
        bool usable = gs->param_mode
                          ? gs->param_enabled[idx] && gs->param_x[idx][0] != '\0' && gs->param_y[idx][0] != '\0'
                          : gs->enabled[idx] && gs->equations[idx][0] != '\0';
        if (usable) return (uint8_t)idx;
    }
    return (uint8_t)cur;
}

/* Move the trace cursor one step in direction @p dir. In function mode,
 * past the edge of the window it pans by half the window (p. 3-10). */
static void trace_step(int dir, double step)
{
    const GraphState_t *gs  = Graph_GetState();
    double              x   = Graph_GetTraceState()->x;
    bool                pan = false;
    if (gs->param_mode) {
        if (dir < 0 ? x > gs->t_min : x < gs->t_max) x += dir * step;
    } else {
        pan = dir < 0 ? !(x > gs->x_min) : !(x < gs->x_max);
        x += dir * step;
        if (pan) {
            double shift = dir * (gs->x_max - gs->x_min) * 0.5;
            Graph_SetWindow(gs->x_min + shift, gs->x_max + shift, gs->y_min, gs->y_max,
                            gs->x_scl, gs->y_scl, gs->x_res);
        }
    }
    Graph_SetTraceX(x);
    Platform_LvglLock();
    if (pan) Graph_Render();
    Graph_DrawTrace(x, Graph_GetTraceState()->eq_idx);
    Platform_LvglUnlock();
}

static void trace_draw(double x, uint8_t eq_idx)
{
    Graph_SetTraceX(x);
    Graph_SetTraceEqIdx(eq_idx);
    Platform_LvglLock();
    Graph_DrawTrace(x, eq_idx);
    Platform_LvglUnlock();
}

bool Trace_HandleKey(Token_t t)
{
    const GraphState_t *gs   = Graph_GetState();
    double              step = gs->param_mode ? gs->t_step : (gs->x_max - gs->x_min) / (double)(GRAPH_W - 1);
    if (step <= 0.0) step = 0.1309;

    switch (t) {
    case TOKEN_LEFT: trace_step(-1, step); return true;
    case TOKEN_RIGHT: trace_step(+1, step); return true;
    case TOKEN_UP: trace_draw(Graph_GetTraceState()->x, trace_next_eq(-1)); return true;
    case TOKEN_DOWN: trace_draw(Graph_GetTraceState()->x, trace_next_eq(+1)); return true;
    case TOKEN_TRACE: /* back to the centre; TRACE does not leave trace */
        trace_draw(gs->param_mode ? (gs->t_min + gs->t_max) * 0.5 : (gs->x_min + gs->x_max) * 0.5,
                   Graph_GetTraceState()->eq_idx);
        return true;
    default:
        if (graph_nav_key(t, trace_stop)) return true;
        Calc_SetMode(MODE_NORMAL);
        Platform_LvglLock();
        Ui_HideAllScreens();
        Platform_LvglUnlock();
        return false; /* fall through to main switch */
    }
}

/*---------------------------------------------------------------------------
 * FreeCursor_HandleKey
 *---------------------------------------------------------------------------*/

/* Move the free cursor by (dx, dy), staying inside the window (p. 3-8). */
static void free_cursor_move(double dx, double dy)
{
    const GraphState_t *gs = Graph_GetState();
    double              x  = Graph_GetFreeCursorState()->x_math;
    double              y  = Graph_GetFreeCursorState()->y_math;
    if ((dx < 0 && x > gs->x_min) || (dx > 0 && x < gs->x_max)) x += dx;
    if ((dy < 0 && y > gs->y_min) || (dy > 0 && y < gs->y_max)) y += dy;
    Graph_SetFreeCursorPos(x, y);
    Graph_SetFreeCursorVisible(true);
    Platform_LvglLock();
    if (s_free_cursor.timer == NULL) UICursor_Start(&s_free_cursor, free_cursor_blink_cb, 500);
    else UICursor_Reset(&s_free_cursor);
    Graph_DrawFreeCursor(x, y);
    Platform_LvglUnlock();
}

bool FreeCursor_HandleKey(Token_t t)
{
    const GraphState_t *gs    = Graph_GetState();
    double              xstep = (gs->x_max - gs->x_min) / (double)(GRAPH_W - 1);
    double              ystep = (gs->y_max - gs->y_min) / (double)(GRAPH_H - 1);

    switch (t) {
    case TOKEN_LEFT: free_cursor_move(-xstep, 0); return true;
    case TOKEN_RIGHT: free_cursor_move(+xstep, 0); return true;
    case TOKEN_UP: free_cursor_move(0, +ystep); return true;
    case TOKEN_DOWN: free_cursor_move(0, -ystep); return true;
    case TOKEN_TRACE: {
        /* Snap crosshair to first active equation at the current X position. */
        double snap_x = gs->param_mode
                            ? (gs->t_min + gs->t_max) * 0.5
                            : Graph_GetFreeCursorState()->x_math;
        Platform_LvglLock();
        free_cursor_stop();
        Platform_LvglUnlock();
        Graph_SetTraceX(snap_x);
        Graph_SetTraceEqIdx(0);
        Ui_NavTo(MODE_GRAPH_TRACE);
        return true;
    }
    case TOKEN_GRAPH:   /* the graph alone; the cursor comes back from the middle */
        Platform_LvglLock();
        GraphCursor_Hide(true);
        Platform_LvglUnlock();
        return true;
    case TOKEN_ENTER:
        if (s_prgm_enter_cb) {
            /* Resume program with current cursor coordinates (guidebook p. 8-13).
             * Rectangular mode stores X/Y; Polar mode (R/θ) is a future extension. */
            double x = Graph_GetFreeCursorState()->x_math;
            double y = Graph_GetFreeCursorState()->y_math;
            Platform_LvglLock();
            free_cursor_stop();
            Platform_LvglUnlock();
            GraphFreeCursorEnterCb_t cb = s_prgm_enter_cb;
            s_prgm_enter_cb             = NULL;
            s_prgm_abort_cb             = NULL;
            cb(x, y);
            return true;
        }
        /* No program waiting: the graph alone; the cursor comes back from
         * where it was (p. 3-9). */
        Platform_LvglLock();
        GraphCursor_Hide(false);
        Platform_LvglUnlock();
        return true;
    case TOKEN_CLEAR:
        if (s_prgm_abort_cb) {
            /* Abort program on CLEAR during graph-input (same as CLEAR elsewhere). */
            Platform_LvglLock();
            free_cursor_stop();
            Ui_HideAllScreens();
            Platform_LvglUnlock();
            GraphFreeCursorAbortCb_t cb = s_prgm_abort_cb;
            s_prgm_enter_cb             = NULL;
            s_prgm_abort_cb             = NULL;
            cb();
            return true;
        }
        /* No program waiting — fall through to normal mode exit. */
        /* FALLTHROUGH */
    default:
        if (graph_nav_key(t, free_cursor_stop)) return true;
        Calc_SetMode(MODE_NORMAL);
        Platform_LvglLock();
        free_cursor_stop();
        Ui_HideAllScreens();
        Platform_LvglUnlock();
        return false; /* fall through to main switch */
    }
}
