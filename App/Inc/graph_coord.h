/**
 * @file    graph_coord.h
 * @brief   Shared coordinate transform helpers for graph.c and graph_draw.c.
 *
 * All four transforms are static inline — zero runtime cost.  Formulas match
 * the former private statics in graph.c, which were the authoritative reference.
 */
#ifndef GRAPH_COORD_H
#define GRAPH_COORD_H
#include "graph.h"  /* GraphState_t, GRAPH_W, GRAPH_H */
#include <math.h>
#include <stdint.h>

#define GRAPH_COORD_MIN_RANGE 1e-9  /* degenerate range guard — below double resolution */

/* Pixel coordinates far off screen are clamped before the cast: converting a
 * double outside int32_t range is undefined behaviour (Y = tan X near an
 * asymptote easily produces 1E16). Callers only need "off screen". */
#define GRAPH_COORD_PX_LIMIT 1000000.0

/* A point is drawn on its nearest dot: 11.95 is row 12, not 11 (truncating
 * would shift everything up to a dot towards the top-left). */
static inline int32_t GraphCoord_ToPx(double v)
{
    if (!(v > -GRAPH_COORD_PX_LIMIT)) return (int32_t)-GRAPH_COORD_PX_LIMIT;  /* also NaN */
    if (v > GRAPH_COORD_PX_LIMIT) return (int32_t)GRAPH_COORD_PX_LIMIT;
    return (int32_t)floor(v + 0.5);
}

static inline int32_t graph_coord_math_x_to_px(const GraphState_t *s, double x)
{
    double range = s->x_max - s->x_min;
    if (fabs(range) < GRAPH_COORD_MIN_RANGE) return 0;
    return GraphCoord_ToPx((x - s->x_min) / range * (GRAPH_W - 1));
}

static inline int32_t graph_coord_math_y_to_px(const GraphState_t *s, double y)
{
    double range = s->y_max - s->y_min;
    if (fabs(range) < GRAPH_COORD_MIN_RANGE) return 0;
    return GraphCoord_ToPx((s->y_max - y) / range * (GRAPH_H - 1));
}

static inline double graph_coord_px_to_math_x(const GraphState_t *s, int32_t px)
{
    return s->x_min +
           (double)px / (double)(GRAPH_W - 1) *
               (s->x_max - s->x_min);
}

static inline double graph_coord_px_to_math_y(const GraphState_t *s, int32_t py)
{
    return s->y_max -
           (double)py / (double)(GRAPH_H - 1) *
               (s->y_max - s->y_min);
}

#endif /* GRAPH_COORD_H */
