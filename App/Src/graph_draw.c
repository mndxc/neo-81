/**
 * @file    graph_draw.c
 * @brief   DRAW (guidebook chapter 5): drawing on the graph itself.
 *
 * A drawing goes into the graph image (PLATFORM_FRAME_IMAGE), the frame
 * graph.c keeps the graph in, so it stays until ClrDraw or a replot (p. 5-3).
 * Call Graph_BeginDrawing() first, then Graph_Render() to show the result.
 *
 * Every dot goes through graph_raster.h, which clips: a line to a point off
 * the screen runs to the edge, a point off the screen is not drawn.
 */
#include "graph_draw.h"
#include "graph.h"          /* GRAPH_W, GRAPH_H, Graph_GetState() */
#include "graph_coord.h"    /* graph_coord_* inline transforms */
#include "graph_raster.h"
#include "calc_engine.h"    /* Calc_EvaluateAt, CalcResult_t, CALC_OK */
#include "calculator_core.h"
#include "calc_state.h"
#include "platform.h"
#include <math.h>

/*---------------------------------------------------------------------------
 * Private state
 *--------------------------------------------------------------------------*/

/* The graph image, drawn on. */
#define image (Platform_GraphFrame(PLATFORM_FRAME_IMAGE))

/*---------------------------------------------------------------------------
 * Public API
 *--------------------------------------------------------------------------*/

void Graph_DrawPixel(int32_t px, int32_t py, uint16_t color) { GraphRaster_Pixel(image, px, py, color); }

uint16_t Graph_GetPixel(int32_t px, int32_t py) { return GraphRaster_Get(image, px, py); }

void Graph_DrawLine(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t color)
{
    GraphRaster_Line(image, x0, y0, x1, y1, color);
}

void Graph_DrawLineAt(double x1, double y1, double x2, double y2, uint16_t color)
{
    const GraphState_t *gs = Graph_GetState();
    GraphRaster_Line(image, graph_coord_math_x_to_px(gs, x1), graph_coord_math_y_to_px(gs, y1),
                     graph_coord_math_x_to_px(gs, x2), graph_coord_math_y_to_px(gs, y2), color);
}

void Graph_DrawPointAt(double x, double y, uint16_t color)
{
    const GraphState_t *gs = Graph_GetState();
    GraphRaster_Pixel(image, graph_coord_math_x_to_px(gs, x), graph_coord_math_y_to_px(gs, y), color);
}

void Graph_TogglePointAt(double x, double y, uint16_t on_color)
{
    const GraphState_t *gs = Graph_GetState();
    int32_t             px = graph_coord_math_x_to_px(gs, x), py = graph_coord_math_y_to_px(gs, y);
    GraphRaster_Pixel(image, px, py, GraphRaster_Get(image, px, py) ? 0x0000 : on_color);
}

void Graph_PlotColumn(uint16_t *frame, const ParsedExpr_t *f, int32_t px, GraphPen_t *pen,
                      uint16_t color)
{
    const GraphState_t *gs      = Graph_GetState();
    CalcResult_t        r       = Calc_Eval(CalcState_Get(), f, graph_coord_px_to_math_x(gs, px), 0.0);
    bool                defined = r.error == CALC_OK && isfinite(r.value);
    GraphPen_To(frame, pen, defined, px, defined ? graph_coord_math_y_to_px(gs, r.value) : 0,
                gs->plot_connected, color);
}

void Graph_PlotFunction(uint16_t *frame, const ParsedExpr_t *f, int32_t from, int32_t to,
                        int32_t step, uint16_t color)
{
    GraphPen_t pen = GRAPH_PEN_UP;
    for (int32_t px = from; px <= to; px += step)
        Graph_PlotColumn(frame, f, px, &pen, color);
}

CalcError_t Graph_DrawF(const char *expr, uint16_t color)
{
    static ParsedExpr_t f;   /* static: 2 KB */
    CalcError_t         err = Graph_ParseFunction(expr, &f);
    if (err != CALC_OK) return err;
    int32_t step = (int32_t)Graph_GetState()->x_res;
    Graph_PlotFunction(image, &f, 0, GRAPH_W - 1, step < 1 ? 1 : step, color);
    return CALC_OK;
}

CalcError_t Graph_Shade(const char *lower_expr, const char *upper_expr,
                        int resolution, double x_beg, double x_end,
                        uint16_t fill_color)
{
    CalcContext_t      *ctx = CalcState_Get();
    static ParsedExpr_t lower_eq, upper_eq;   /* static: 2 KB each */
    CalcError_t         err = Graph_ParseFunction(lower_expr, &lower_eq);
    if (err == CALC_OK) err = Graph_ParseFunction(upper_expr, &upper_eq);
    if (err != CALC_OK) return err;

    const GraphState_t *gs = Graph_GetState();
    if (x_beg > x_end) {
        double tmp = x_beg;
        x_beg      = x_end;
        x_end      = tmp;
    }
    int32_t px_beg = graph_coord_math_x_to_px(gs, x_beg);
    int32_t px_end = graph_coord_math_x_to_px(gs, x_end);
    if (px_beg < 0) px_beg = 0;
    if (px_end >= GRAPH_W) px_end = GRAPH_W - 1;

    /* The two functions, then the fill where lower < upper, every
     * resolution-th column. */
    Graph_PlotFunction(image, &lower_eq, px_beg, px_end, 1, fill_color);
    Graph_PlotFunction(image, &upper_eq, px_beg, px_end, 1, fill_color);
    for (int32_t px = px_beg; px <= px_end; px++) {
        if (resolution > 1 && (px % resolution) != 0) continue;
        double       x    = graph_coord_px_to_math_x(gs, px);
        CalcResult_t r_lo = Calc_Eval(ctx, &lower_eq, x, 0.0);
        CalcResult_t r_hi = Calc_Eval(ctx, &upper_eq, x, 0.0);
        if (r_lo.error != CALC_OK || r_hi.error != CALC_OK || !isfinite(r_lo.value) || !isfinite(r_hi.value))
            continue;
        if (!(r_lo.value < r_hi.value)) continue;
        GraphRaster_Fill(image, px, graph_coord_math_y_to_px(gs, r_hi.value),
                         px, graph_coord_math_y_to_px(gs, r_lo.value), fill_color);
    }
    return CALC_OK;
}
