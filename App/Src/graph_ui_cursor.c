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
#include "graph_coord.h"
#include <math.h>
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
    if (recentre)   /* the middle dot */
        Graph_SetFreeCursorPos(graph_coord_px_to_math_x(gs, GRAPH_W / 2), graph_coord_px_to_math_y(gs, GRAPH_H / 2));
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

/* The points TRACE stops on (p. 3-10, 4-5). A function's are its plotted
 * points: every Xres-th column from column 0. A parametric pair's are
 * T = Tmin + k·Tstep for k = 0..trace_last_k(). */
static int32_t trace_xres(void)
{
    int32_t xres = (int32_t)Graph_GetState()->x_res;
    return xres < 1 ? 1 : xres;
}

static double trace_t_step(void)
{
    double step = Graph_GetState()->t_step;
    return step > 0.0 ? step : 0.1309;
}

static int32_t trace_last_k(void)
{
    const GraphState_t *gs   = Graph_GetState();
    double              span = (gs->t_max - gs->t_min) / trace_t_step();
    return span <= 0.0 ? 0 : span > 100000.0 ? 100000
                                             : (int32_t)floor(span + 1e-9);
}

static int32_t trace_k(double t)
{
    int32_t k = (int32_t)floor((t - Graph_GetState()->t_min) / trace_t_step() + 0.5);
    int32_t n = trace_last_k();
    return k < 0 ? 0 : k > n ? n
                             : k;
}

double GraphCursor_TraceMiddle(void)
{
    const GraphState_t *gs = Graph_GetState();
    if (gs->param_mode) return gs->t_min + (double)trace_k((gs->t_min + gs->t_max) * 0.5) * trace_t_step();
    int32_t xres = trace_xres();
    int32_t col  = (int32_t)floor((GRAPH_W - 1) / 2.0 / xres + 0.5) * xres;
    return graph_coord_px_to_math_x(gs, col);
}

/* Move the trace cursor to the next point in direction @p dir. A function's
 * trace past the edge of the screen pans the window when Xres is 1 (p.
 * 3-10), by a whole number of dots so the plotted points stay put; with
 * another Xres, and in parametric mode, it stops at the last point. */
static void trace_step(int dir)
{
    const GraphState_t *gs  = Graph_GetState();
    double              x   = Graph_GetTraceState()->x;
    bool                pan = false;
    if (gs->param_mode) {
        int32_t k = trace_k(x) + dir, n = trace_last_k();
        k = k < 0 ? 0 : k > n ? n
                              : k;
        x = gs->t_min + (double)k * trace_t_step();
    } else {
        int32_t xres = trace_xres();
        int32_t col  = graph_coord_math_x_to_px(gs, x) + dir * xres;
        if (col < 0 || col > GRAPH_W - 1) {
            if (xres != 1) return;
            int32_t shift = dir * (GRAPH_W / 2);   /* dots */
            double  dw    = (gs->x_max - gs->x_min) / (GRAPH_W - 1);
            Graph_SetWindow(gs->x_min + shift * dw, gs->x_max + shift * dw, gs->y_min, gs->y_max,
                            gs->x_scl, gs->y_scl, gs->x_res);
            col -= shift;
            pan = true;
        }
        x = graph_coord_px_to_math_x(gs, col);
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
    switch (t) {
    case TOKEN_LEFT: trace_step(-1); return true;
    case TOKEN_RIGHT: trace_step(+1); return true;
    case TOKEN_UP: trace_draw(Graph_GetTraceState()->x, trace_next_eq(-1)); return true;
    case TOKEN_DOWN: trace_draw(Graph_GetTraceState()->x, trace_next_eq(+1)); return true;
    case TOKEN_TRACE: /* back to the middle; TRACE does not leave trace */
        trace_draw(GraphCursor_TraceMiddle(), Graph_GetTraceState()->eq_idx);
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

/* Move the free cursor @p dc columns and @p dr rows, from dot to dot,
 * staying on the screen (p. 3-9): it is always on a dot, and shows that
 * dot's coordinates. */
static void free_cursor_move(int32_t dc, int32_t dr)
{
    const GraphState_t *gs  = Graph_GetState();
    int32_t             col = graph_coord_math_x_to_px(gs, Graph_GetFreeCursorState()->x_math) + dc;
    int32_t             row = graph_coord_math_y_to_px(gs, Graph_GetFreeCursorState()->y_math) + dr;
    col                     = col < 0 ? 0 : col > GRAPH_W - 1 ? GRAPH_W - 1
                                                              : col;
    row                     = row < 0 ? 0 : row > GRAPH_H - 1 ? GRAPH_H - 1
                                                              : row;
    double x                = graph_coord_px_to_math_x(gs, col);
    double y                = graph_coord_px_to_math_y(gs, row);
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
    switch (t) {
    case TOKEN_LEFT: free_cursor_move(-1, 0); return true;
    case TOKEN_RIGHT: free_cursor_move(+1, 0); return true;
    case TOKEN_UP: free_cursor_move(0, -1); return true;
    case TOKEN_DOWN: free_cursor_move(0, +1); return true;
    case TOKEN_TRACE:   /* TRACE begins at the middle of the first function (p. 3-10) */
        Platform_LvglLock();
        free_cursor_stop();
        Platform_LvglUnlock();
        Ui_NavTo(MODE_GRAPH_TRACE);
        return true;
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
