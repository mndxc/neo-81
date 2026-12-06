/**
 * @file    graph_raster.h
 * @brief   Drawing on a graph frame: every dot, line and mark of the graph
 *          goes through these.
 *
 * A frame is GRAPH_W × GRAPH_H RGB565 pixels. Coordinates are dots (column,
 * row) and may be anywhere, far off the screen included (graph_coord.h keeps
 * them within ±GRAPH_COORD_PX_LIMIT). What falls outside the frame is
 * clipped, so a line to a point off the screen still runs to the edge.
 *
 * Plain C, no LVGL: host tests can draw with it directly.
 */
#ifndef GRAPH_RASTER_H
#define GRAPH_RASTER_H

#include <stdbool.h>
#include <stdint.h>

/** One dot; nothing if it is off the frame. */
void GraphRaster_Pixel(uint16_t *frame, int32_t x, int32_t y, uint16_t color);

/** The dot at (x, y); 0 (off) outside the frame. */
uint16_t GraphRaster_Get(const uint16_t *frame, int32_t x, int32_t y);

/** A line between two dots, both ends included (Bresenham), clipped. */
void GraphRaster_Line(uint16_t *frame, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t color);

/** A + mark centred on (x, y), its arms @p arm dots long. */
void GraphRaster_Cross(uint16_t *frame, int32_t x, int32_t y, int32_t arm, uint16_t color);

/** A rectangle's outline, corners given in any order. */
void GraphRaster_Box(uint16_t *frame, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t color);

/** A filled rectangle, corners given in any order. */
void GraphRaster_Fill(uint16_t *frame, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t color);

/**
 * A pen plotting a curve one sample at a time: Y= functions, parametric
 * pairs, DrawF and Shade('s bounds all plot through one. Each defined sample
 * is a dot; in Connected it is joined to the previous one by a line (to or
 * from off the screen as well, guidebook p. 3-3). An undefined sample lifts
 * the pen: the curve has a gap there.
 */
typedef struct {
    int32_t x, y;
    bool    down;   /* a previous sample to join to */
} GraphPen_t;

#define GRAPH_PEN_UP ((GraphPen_t){0, 0, false})

/** Plot the next sample: @p defined false is a gap. */
void GraphPen_To(uint16_t *frame, GraphPen_t *pen, bool defined, int32_t x, int32_t y,
                 bool connected, uint16_t color);

#endif /* GRAPH_RASTER_H */
