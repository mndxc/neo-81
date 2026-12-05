/**
 * @file    graph_draw.h
 * @brief   DRAW (guidebook chapter 5): drawing on the graph itself.
 *
 * Drawings go into the graph image, the frame graph.c keeps the graph in:
 * they stay until ClrDraw (Graph_ClearDrawings) or a replot (p. 5-3). Call
 * Graph_BeginDrawing() first, which brings the graph up to date, and
 * Graph_Render() after, to show it. Pixel coordinates are the canvas's.
 */
#ifndef GRAPH_DRAW_H
#define GRAPH_DRAW_H

#include <stdint.h>
#include <stdbool.h>

/** Sets one pixel of the graph (PT-On, PT-Off: 0x0000 is off). */
void Graph_DrawPixel(int32_t px, int32_t py, uint16_t color);

/** One pixel of the graph, RGB565; 0x0000 is off (PT-Chg reads it). */
uint16_t Graph_GetPixel(int32_t px, int32_t py);

/** Draws a Bresenham line between two pixels of the graph (Line(). */
void Graph_DrawLine(int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                    uint16_t color);

/**
 * @brief Evaluates expr at every pixel column and draws the resulting curve
 *        onto the graph (DrawF).
 */
void Graph_DrawF(const char *expr, uint16_t color);

/**
 * @brief Shades the area between two X-expressions on the graph.
 *
 * Implements the full TI-81 Shade( specification (guidebook p. 5-8):
 *   Shade(lowerfunc, upperfunc [, resolution, Xbeg, Xend])
 *
 * Both expressions are evaluated per pixel column. Only columns where
 * lowerfunc < upperfunc are filled. Resolution (1–8) controls fill density:
 * 1 fills every column, 2 fills every 2nd column, etc. Xbeg/Xend clip the
 * shaded region. The two boundary curves are also drawn.
 *
 * @param lower_expr    Infix expression in X for the lower boundary
 * @param upper_expr    Infix expression in X for the upper boundary
 * @param resolution    Fill density 1–8 (1 = every column)
 * @param x_beg         Left math-world X boundary
 * @param x_end         Right math-world X boundary
 * @param fill_color    RGB565 colour for both fill and boundary curves
 */
void Graph_Shade(const char *lower_expr, const char *upper_expr,
                 int resolution, double x_beg, double x_end,
                 uint16_t fill_color);

#endif /* GRAPH_DRAW_H */
