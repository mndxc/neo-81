/**
 * @file    graph.h
 * @brief   Graphing subsystem — Y= equation renderer and STAT plot functions.
 */
#ifndef GRAPH_MODULE_H
#define GRAPH_MODULE_H

#include "app_common.h"   /* GraphState_t, StatData_t */
#include "calc_engine.h"  /* CalcError_t */
#include "lvgl.h"
#include <stdbool.h>
#include <stddef.h>

/*---------------------------------------------------------------------------
 * Constants
 *--------------------------------------------------------------------------*/
#define GRAPH_W 320
#define GRAPH_H 240     /* Full display height */

/** Byte length of each equation string buffer (including NUL terminator). */
#define GRAPH_EQUATION_BUF_LEN 64

/*---------------------------------------------------------------------------
 * Graph state accessor API
 *
 * graph_state is owned by graph.c. All external reads go through
 * Graph_GetState(); all writes go through the named setters below.
 * Callers must already hold Platform_LvglLock() when calling setters that are
 * immediately followed by LVGL display updates in the same critical section.
 *--------------------------------------------------------------------------*/

/** Read-only view of the graph state. */
const GraphState_t *Graph_GetState(void);

/** Write accessors — thin wrappers; no validation, no lock acquisition. */
void Graph_SetEquationEnabled(uint8_t idx, bool enabled);
void Graph_SetWindow(double xmin, double xmax, double ymin, double ymax,
                     double xscl, double yscl, double xres);
void Graph_SetParamEnabled(uint8_t idx, bool enabled);
void Graph_SetParamWindow(double tmin, double tmax, double tstep);
void Graph_SetParamMode(bool param);
void Graph_SetConnectedMode(bool connected);
void Graph_SetSequentialMode(bool sequential);
void Graph_SetGridOn(bool on);
void Graph_SetPolarDisplay(bool polar);
void Graph_SetActive(bool active);

/**
 * Mutable buffer accessors — for in-place string editing in the YEQ and
 * parametric editors.  Callers must not write past GRAPH_EQUATION_BUF_LEN-1
 * bytes and must NUL-terminate.
 */
char *Graph_GetEquationBuf(uint8_t idx);
char *Graph_GetParamEquationXBuf(uint8_t pair);
char *Graph_GetParamEquationYBuf(uint8_t pair);

/*---------------------------------------------------------------------------
 * Function declarations
 *--------------------------------------------------------------------------*/

/**
 * @brief Creates the graph screen LVGL objects.
 *        Call once during UI initialisation.
 */
void Graph_Init(lv_obj_t *parent);

/**
 * @brief Shows the graph on the canvas, without a cursor. "Smart Graph"
 *        (guidebook p. 3-8): replots only if a function, its selection, a
 *        variable one uses, RANGE or a graph MODE setting changed since the
 *        last plot, or after ClrDraw; otherwise shows the graph as it was,
 *        drawings included. Does nothing when Xmin >= Xmax or Ymin >= Ymax.
 */
void Graph_Render(void);

/**
 * @brief Before drawing on the graph (DRAW, guidebook p. 5-3): brings the
 *        graph image up to date as Graph_Render would, without showing it.
 *        The drawing then goes into the image (graph_draw.h). False when
 *        there is no graph to draw on (an impossible RANGE).
 */
bool Graph_BeginDrawing(void);

/**
 * @brief Parses a function of X to draw (DrawF, Shade(), checked as a
 *        selected Y= function is: the error that would stop graphing it
 *        (ERROR 06 SYNTAX, even one that only shows when evaluated, as in
 *        "X+"), or CALC_OK with @p out ready for Calc_Eval.
 */
CalcError_t Graph_ParseFunction(const char *text, ParsedExpr_t *out);

/**
 * @brief ClrDraw (p. 5-4): the next Graph_Render replots, so every drawing
 *        (DRAW and STAT DRAW) is gone.
 */
void Graph_ClearDrawings(void);

/**
 * @brief Shows or hides the graph screen.
 */
void Graph_SetVisible(bool visible);

/**
 * @brief Shows the graph (Graph_Render) and draws a trace cursor at math coordinate x.
 *        Updates the X/Y readout label. eq_idx selects which Y= equation to
 *        evaluate for the Y value (0–GRAPH_NUM_EQ-1).
 */
void Graph_DrawTrace(double x, uint8_t eq_idx);

/**
 * @brief Clears the X/Y readout label left by Graph_DrawTrace.
 */
void Graph_ClearTrace(void);

/** The coordinate readouts at the bottom of the graph (p. 3-9, 3-10, 4-5). */
typedef enum {
    GRAPH_READOUT_X,   /* "X=…", or "R=…" in Polar */
    GRAPH_READOUT_Y,   /* "Y=…", or "θ=…" in Polar */
    GRAPH_READOUT_T,   /* "T=…", parametric TRACE only */
} GraphReadout_t;

/** The text a readout shows, "" when it is hidden. */
const char *Graph_ReadoutText(GraphReadout_t which);

/**
 * @brief Shows the graph (Graph_Render) and draws a free-roaming crosshair at
 *        math coordinate (x, y). Updates the X=/Y= readout labels.
 *        White crosshair — distinct from the green trace cursor.
 */
void Graph_DrawFreeCursor(double x, double y);

/**
 * @brief Shows the graph image without crosshair pixels. Coordinate labels
 *        are left unchanged. Called by the blink timer to hide the cursor
 *        between flashes. Must be called under Platform_LvglLock().
 */
void Graph_EraseFreeCursor(void);

/**
 * @brief Invalidates all per-equation postfix caches so the next render
 *        re-parses equations from graph_state.  Call when param_mode changes.
 */
void Graph_InvalidateCache(void);

/**
 * @brief Draws the ZBox rubber-band overlay on the graph canvas.
 *        Shows the graph (Graph_Render) then overlays:
 *          - A yellow crosshair at the current cursor (px, py).
 *          - A white rectangle from (px1, py1) to (px, py) once the first
 *            corner has been set (corner1_set = true).
 *        Updates the X/Y readout label with the math coordinates of (px, py).
 */
void Graph_DrawZBox(int32_t px, int32_t py,
                    int32_t px1, int32_t py1,
                    bool corner1_set);

/**
 * @brief Show the graph (Graph_Render), draw an optional preview line from (px1,py1)
 *        to (px,py), then draw the cursor crosshair at (px,py).
 *        Used by DrawCursor_HandleKey for Line( second-pick preview.
 */
void Graph_DrawLineCursor(int32_t px, int32_t py,
                          bool has_preview, int32_t px1, int32_t py1);

/**
 * @brief Draws a scatter plot of the stat data list onto the graph canvas.
 *        Each point is rendered as a 3×3 cross. Like every STAT DRAW plot,
 *        it is drawn on the graph of the selected functions and stays until
 *        ClrDraw (guidebook p. 7-14); shows the graph.
 */
void Graph_DrawScatter(const StatData_t *d);

/**
 * @brief Draws a scatter plot with consecutive points connected by lines,
 *        on the graph as Graph_DrawScatter; shows the graph.
 */
void Graph_DrawXYLine(const StatData_t *d);

/**
 * @brief Draws a histogram of the X values (bars Xscl wide, p. 7-15), on
 *        the graph as Graph_DrawScatter; shows the graph.
 */
CalcError_t Graph_DrawHistogram(const StatData_t *d);
/* Returns CALC_ERR_INVALID (ERROR 16), drawing nothing, when Xscl <= 0 or
 * (Xmax-Xmin)/Xscl > 36 (p. B-6). */

/** An error that stopped graphing. Errors 01-04 never do: they only leave a
 *  point undefined (p. B-4); any other shows the error screen (p. 1-26). */
typedef struct {
    CalcError_t err;      /**< CALC_OK: none */
    int8_t      row;      /**< Goto Error's row: Y= (0-3, Y1-Y4) or, in Param,
                               the parametric Y= (0-5: X1t, Y1t, X2t...); -1: no Goto */
    uint16_t    offset;   /**< byte in that row's text where the error is */
} GraphPlotError_t;

/** The error that last stopped graphing, once: true and @p out filled if
 *  there was one since the last call. Graph_Render and Graph_BeginDrawing
 *  draw nothing when one happens; the dispatcher shows it after the key. */
bool Graph_TakePlotError(GraphPlotError_t *out);

/** True if the graph screen is currently visible. */
bool Graph_IsVisible(void);

/** Converts math-world X to canvas pixel column (clamped to [0, GRAPH_W-1]). */
int32_t Graph_MathXToPx(double x);

/** Converts math-world Y to canvas pixel row (clamped to [0, GRAPH_H-1]). */
int32_t Graph_MathYToPx(double y);

/**
 * @brief Unified graph-mode key dispatcher.
 *
 * Single entry point called by Dispatch_Token for all graph sub-modes.
 * Reads the current CalcMode_t and delegates to the appropriate per-mode
 * handler (Yeq_HandleKey, Trace_HandleKey, etc.).  Owns the full
 * round-trip: mode check → handler → optional re-render.
 */
bool Graph_HandleKey(Token_t t);

/*---------------------------------------------------------------------------
 * Cursor state types and accessors
 *
 * These three structs are separate from GraphState_t (which owns equations,
 * window, and mode flags).  Cursor state is transient — it is never persisted
 * to FLASH and is reset whenever graph rendering restarts.
 *
 * Owned by graph.c; graph_ui.c reads via const pointers and writes via the
 * named setters below.  All setters are thin wrappers with no lock acquisition;
 * callers must hold Platform_LvglLock() when a setter is followed by a draw call in
 * the same critical section.
 *--------------------------------------------------------------------------*/

typedef struct {
    double  x;       /* Current trace x (or t in param mode) position */
    uint8_t eq_idx;  /* Which equation / parametric pair the crosshair is on */
} TraceState_t;

typedef struct {
    double x_math;
    double y_math;
    bool   cursor_visible;
} FreeCursorState_t;

typedef struct {
    int32_t px, py;   /**< Current crosshair cursor position, in pixels. */
    int32_t px1, py1;  /**< First anchored corner, in pixels; valid only when corner1_set
                          *   is true. No ordering guarantee vs. (px,py) — normalize before use. */
    bool    corner1_set; /**< True after the user has pressed ENTER to anchor the first corner. */
} ZBoxState_t;

const TraceState_t *Graph_GetTraceState(void);
void                Graph_SetTraceX(double x);
void                Graph_SetTraceEqIdx(uint8_t idx);

const FreeCursorState_t *Graph_GetFreeCursorState(void);
void                     Graph_SetFreeCursorPos(double x, double y);
void                     Graph_SetFreeCursorVisible(bool v);

const ZBoxState_t *Graph_GetZBoxState(void);
void               Graph_SetZBoxCursorPos(int32_t px, int32_t py);
void               Graph_SetZBoxCorner1(int32_t px1, int32_t py1);
void               Graph_ClearZBoxCorner1(void);
void               Graph_ResetZBox(void);

#endif /* GRAPH_MODULE_H */