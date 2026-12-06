/**
 * @file    graph_raster.c
 * @brief   Drawing on a graph frame, clipped (graph_raster.h).
 */
#include "graph_raster.h"
#include "graph.h"   /* GRAPH_W, GRAPH_H */
#include <math.h>

void GraphRaster_Pixel(uint16_t *frame, int32_t x, int32_t y, uint16_t color)
{
    if (x < 0 || x >= GRAPH_W || y < 0 || y >= GRAPH_H) return;
    frame[y * GRAPH_W + x] = color;
}

uint16_t GraphRaster_Get(const uint16_t *frame, int32_t x, int32_t y)
{
    if (x < 0 || x >= GRAPH_W || y < 0 || y >= GRAPH_H) return 0;
    return frame[y * GRAPH_W + x];
}

/* Liang-Barsky: shorten the segment to the frame. False if it misses. */
static bool clip_to_frame(double *x0, double *y0, double *x1, double *y1)
{
    double       t0 = 0.0, t1 = 1.0, dx = *x1 - *x0, dy = *y1 - *y0;
    const double p[4] = {-dx, dx, -dy, dy};
    const double q[4] = {*x0, (GRAPH_W - 1) - *x0, *y0, (GRAPH_H - 1) - *y0};
    for (int i = 0; i < 4; i++) {
        if (p[i] == 0.0) {
            if (q[i] < 0.0) return false;   /* parallel to this edge, outside it */
            continue;
        }
        double t = q[i] / p[i];
        if (p[i] < 0.0) {
            if (t > t1) return false;
            if (t > t0) t0 = t;
        } else {
            if (t < t0) return false;
            if (t < t1) t1 = t;
        }
    }
    double sx = *x0, sy = *y0;
    *x0 = sx + t0 * dx;
    *y0 = sy + t0 * dy;
    *x1 = sx + t1 * dx;
    *y1 = sy + t1 * dy;
    return true;
}

static int32_t round_px(double v) { return (int32_t)floor(v + 0.5); }

void GraphRaster_Line(uint16_t *frame, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t color)
{
    double fx0 = x0, fy0 = y0, fx1 = x1, fy1 = y1;
    if (!clip_to_frame(&fx0, &fy0, &fx1, &fy1)) return;
    int32_t cx = round_px(fx0), cy = round_px(fy0), ex = round_px(fx1), ey = round_px(fy1);

    int32_t dx = ex - cx, dy = ey - cy;
    int32_t ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    int32_t sx = dx >= 0 ? 1 : -1, sy = dy >= 0 ? 1 : -1;
    int32_t err = ax - ay;
    for (;;) {
        GraphRaster_Pixel(frame, cx, cy, color);
        if (cx == ex && cy == ey) break;
        int32_t e2 = 2 * err;
        if (e2 > -ay) {
            err -= ay;
            cx += sx;
        }
        if (e2 < ax) {
            err += ax;
            cy += sy;
        }
    }
}

void GraphRaster_Cross(uint16_t *frame, int32_t x, int32_t y, int32_t arm, uint16_t color)
{
    for (int32_t d = -arm; d <= arm; d++) {
        GraphRaster_Pixel(frame, x + d, y, color);
        GraphRaster_Pixel(frame, x, y + d, color);
    }
}

void GraphRaster_Box(uint16_t *frame, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t color)
{
    GraphRaster_Line(frame, x0, y0, x1, y0, color);
    GraphRaster_Line(frame, x0, y1, x1, y1, color);
    GraphRaster_Line(frame, x0, y0, x0, y1, color);
    GraphRaster_Line(frame, x1, y0, x1, y1, color);
}

void GraphRaster_Fill(uint16_t *frame, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t color)
{
    int32_t xl = x0 < x1 ? x0 : x1, xh = x0 < x1 ? x1 : x0;
    int32_t yl = y0 < y1 ? y0 : y1, yh = y0 < y1 ? y1 : y0;
    if (xl < 0) xl = 0;
    if (yl < 0) yl = 0;
    if (xh > GRAPH_W - 1) xh = GRAPH_W - 1;
    if (yh > GRAPH_H - 1) yh = GRAPH_H - 1;
    for (int32_t y = yl; y <= yh; y++)
        for (int32_t x = xl; x <= xh; x++)
            frame[y * GRAPH_W + x] = color;
}

void GraphPen_To(uint16_t *frame, GraphPen_t *pen, bool defined, int32_t x, int32_t y,
                 bool connected, uint16_t color)
{
    if (!defined) {
        pen->down = false;
        return;
    }
    if (connected && pen->down) GraphRaster_Line(frame, pen->x, pen->y, x, y, color);
    else GraphRaster_Pixel(frame, x, y, color);
    *pen = (GraphPen_t){x, y, true};
}
