/**
 * @file    graph_probe.h
 * @brief   Check the graph the calculator shows against what it should show.
 *
 * One way to test every graphing feature. A test describes the picture it
 * expects in maths terms ("Y1 is sin X", "a line from (-5,-5) to (5,5)",
 * "the TRACE cursor at X=2 on Y1"). The probe turns that into pixels with its
 * own geometry, written from the guidebook and not from graph.c, and checks
 * every pixel of the graph against it.
 *
 * The geometry (guidebook p. 3-7, 3-8): the window spans the dots edge to
 * edge. Column 0 is Xmin and column GRAPH_W-1 is Xmax; row 0 is Ymax and row
 * GRAPH_H-1 is Ymin. A point is drawn on its nearest dot. A function is
 * evaluated at the X of every Xres-th column, starting with column 0.
 *
 * The expected picture is a stack of layers in drawing order: the black
 * background, the grid, the axes, the tick marks, then each function or
 * drawing. A layer says which pixels it MUST colour (a plotted point, an
 * axis) and which it MAY colour (the dots that make up the line between two
 * points: anything within 1.5 dots of the true line). A pixel must be the
 * colour of the topmost layer that must colour it, or of a layer above that
 * one which may. Lines must also be unbroken: every point along a line has a
 * pixel of its colour within one dot.
 *
 * Verifying reads the graph image (the plot and its drawings, no cursor);
 * verifying the screen reads what the display shows, with the cursors and
 * readouts. A failure prints the pixel, the layers there, and a character
 * map of the actual and the expected picture around it. Set
 * GRAPH_PROBE_DUMP=<dir> to also get both as PPM images.
 *
 * Typical use:
 *     GraphProbe_Reset();
 *     GraphProbe_SetY(0, "X^2");
 *     UiTest_Press("GRAPH");
 *     GraphProbe_Begin();
 *     GraphProbe_ExpectFunction(0, square);
 *     GraphProbe_Verify("Y1=X^2");
 */
#ifndef GRAPH_PROBE_H
#define GRAPH_PROBE_H

#include <stdbool.h>
#include <stdint.h>
#include "graph.h"

/** A function the test computes itself, in C: the oracle. NAN where undefined. */
typedef double (*GraphProbeFn)(double);

/* ---- Colours (RGB565, as the display shows them) ------------------------ */

uint16_t GraphProbe_Rgb565(uint32_t rgb);
/** The colour of Y= function @p slot (0 = Y1), or of parametric pair @p slot. */
uint16_t GraphProbe_CurveColor(int slot);
#define GRAPH_PROBE_WHITE  0xFFFFu
#define GRAPH_PROBE_BLACK  0x0000u
#define GRAPH_PROBE_SHADE  0x8410u   /* Shade( */
#define GRAPH_PROBE_TRACE  0x07E0u   /* the TRACE cursor */
#define GRAPH_PROBE_YELLOW 0xFFE0u  /* ZOOM and DRAW cursors */

/* ---- Geometry: the probe's own, from the guidebook ---------------------- */

/** Column / row of math X / Y, unrounded: 0.5 is halfway between two dots. */
double GraphProbe_ColF(double x);
double GraphProbe_RowF(double y);
/** The nearest dot (may be off the screen). */
int GraphProbe_Col(double x);
int GraphProbe_Row(double y);
/** Math X / Y of a column / row. */
double GraphProbe_X(int col);
double GraphProbe_Y(int row);
/** Size of one dot in math units. */
double GraphProbe_DotWidth(void);
double GraphProbe_DotHeight(void);

/* ---- Setting up ---------------------------------------------------------- */

/** A fresh calculator, graph cleared: home screen, Function, Connected,
 *  Sequential, Grid Off, Rect, Radian, standard RANGE, zoom factors 4, no
 *  functions, no drawings. */
void GraphProbe_Reset(void);
/** Y= function @p slot (0 = Y1) is @p expr, selected; "" clears it. */
void GraphProbe_SetY(int slot, const char *expr);
/** Parametric pair @p pair is X = @p x, Y = @p y, selected. */
void GraphProbe_SetParam(int pair, const char *x, const char *y);

/* ---- The expected picture ------------------------------------------------ */

/** Starts a picture: black, then the grid (if on), the axes and the tick
 *  marks of the current RANGE. */
void GraphProbe_Begin(void);

/** Y= function @p slot plotted as the MODE and RANGE say: every Xres-th
 *  column, joined in Connected, in the slot's colour. */
void GraphProbe_ExpectFunction(int slot, GraphProbeFn f);

/** Parametric pair @p pair plotted from Tmin to Tmax by Tstep. */
void GraphProbe_ExpectParametric(int pair, GraphProbeFn x, GraphProbeFn y);

/** DrawF @p f: drawn as a function (Xres, Connected or Dot), in @p color. */
void GraphProbe_ExpectDrawF(GraphProbeFn f, uint16_t color);

/** Shade(lower, upper, res, xbeg, xend): the two functions drawn between
 *  xbeg and xend, and every res-th column filled where lower < upper. */
void GraphProbe_ExpectShade(GraphProbeFn lower, GraphProbeFn upper, int res,
                            double xbeg, double xend, uint16_t color);

/** A line between two math points (DRAW Line(), clipped to the screen. */
void GraphProbe_ExpectLine(double x1, double y1, double x2, double y2, uint16_t color);
/** The same between two dots. */
void GraphProbe_ExpectLinePx(int c1, int r1, int c2, int r2, uint16_t color);
/** One dot at a math point; nothing if it is off the screen. */
void GraphProbe_ExpectPoint(double x, double y, uint16_t color);
void GraphProbe_ExpectPointPx(int col, int row, uint16_t color);
/** A + mark of arms @p arm dots long (a scatter point: arm 1). */
void GraphProbe_ExpectCrossPx(int col, int row, int arm, uint16_t color);
/** A filled rectangle of dots, corners included. */
void GraphProbe_ExpectRectPx(int c0, int r0, int c1, int r1, uint16_t color);
/** A rectangle's outline. */
void GraphProbe_ExpectBoxPx(int c0, int r0, int c1, int r1, uint16_t color);

/* Overlays: on the screen only, not in the graph image. */

/** A cursor: a + mark centred on a dot. */
void GraphProbe_ExpectCursorPx(int col, int row, int arm, uint16_t color);
/** A rectangle's outline over the graph (ZOOM Box). */
void GraphProbe_ExpectOverlayBoxPx(int c0, int r0, int c1, int r1, uint16_t color);
/** A line over the graph (the DRAW Line( preview). */
void GraphProbe_ExpectOverlayLinePx(int c1, int r1, int c2, int r2, uint16_t color);

/* ---- Checking ------------------------------------------------------------ */

/** Checks the graph image against the expected picture; fails the test. */
void GraphProbe_Verify(const char *what);
/** Checks the screen: the picture, its overlays, and the readouts (any
 *  pixel is allowed in the bottom band while a readout shows, and in T's
 *  line above its left half while T does). */
void GraphProbe_VerifyScreen(const char *what);

/* ---- Readouts ------------------------------------------------------------ */

/** The readout's text, "" when it is hidden. */
const char *GraphProbe_Readout(GraphReadout_t which);
/** The number it shows ("X=1.25" -> 1.25); NAN when hidden or blank. */
double GraphProbe_ReadoutValue(GraphReadout_t which);
/** Asserts the readout shows @p name followed by a number that rounds to
 *  @p value as the readout's format does (4 decimals or 4 significant digits). */
void GraphProbe_AssertReadout(GraphReadout_t which, const char *name, double value);

#endif /* GRAPH_PROBE_H */
