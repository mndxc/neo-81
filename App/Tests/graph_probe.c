/**
 * @file    graph_probe.c
 * @brief   Check the graph against the picture it should show (graph_probe.h).
 */

#include "graph_probe.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "unity.h"
#include "ui_test.h"
#include "graph_ui_range.h"
#include "ui_palette.h"
#include "calc_state.h"
#include "calc_engine.h"   /* CALC_SYM_NEG, Calc_NumberTextValue */
#include "platform.h"

#define W GRAPH_W
#define H GRAPH_H

/* This firmware's drawing style: what the guidebook leaves to the screen. */
#define TICK_ARM       3    /* a tick mark reaches 3 dots each side of its axis */
#define LINE_SLACK     1.5  /* a line's dots lie within 1.5 dots of the true line */
#define READOUT_T_ROWS 21 /* T's line above them, in the left half */
#define READOUT_ROWS   22   /* the coordinate readouts cover the bottom rows */

#define PI 3.14159265358979323846

#define MAX_LAYERS 48
#define MAX_SEGS   20000
#define MUST       1u
#define MAY        2u

enum { RANK_BACKGROUND = 0,
       RANK_GRID,
       RANK_AXES,
       RANK_TICKS,
       RANK_CURVES   = 10,
       RANK_DRAWINGS = 100,
       RANK_OVERLAYS = 1000 };

typedef struct {
    char     name[48];
    uint16_t color;
    int      rank;     /* layers draw in rank order; equal ranks in any order */
    bool     overlay;  /* on the screen only */
    bool     any;      /* any colour may show (text) */
    uint8_t  px[H][W]; /* MUST | MAY bits */
} Layer;

typedef struct {   /* a line that must be unbroken, in dot coordinates, on screen */
    int    layer;
    double c0, r0, c1, r1;
} Seg;

static Layer s_layers[MAX_LAYERS];
static int   s_nlayers;
static Seg   s_segs[MAX_SEGS];
static int   s_nsegs;
static int   s_next_drawing_rank;
static int   s_next_overlay_rank;

/* ---- Colours ---------------------------------------------------------------- */

uint16_t GraphProbe_Rgb565(uint32_t rgb)
{
    uint32_t r = (rgb >> 16) & 0xFFu, g = (rgb >> 8) & 0xFFu, b = rgb & 0xFFu;
    return (uint16_t)(((r & 0xF8u) << 8) | ((g & 0xFCu) << 3) | (b >> 3));
}

uint16_t GraphProbe_CurveColor(int slot)
{
    static const uint32_t k[] = {COLOR_CURVE_Y1, COLOR_CURVE_Y2, COLOR_CURVE_Y3, COLOR_CURVE_Y4};
    return GraphProbe_Rgb565(k[slot & 3]);
}

/* One character per colour, for the maps a failure prints. */
static char color_char(uint16_t c)
{
    static const struct {
        uint32_t rgb;
        char     ch;
    } k[] = {
        {COLOR_BLACK, '.'},
        {COLOR_CURVE_Y1, '1'},
        {COLOR_CURVE_Y2, '2'},
        {COLOR_CURVE_Y3, '3'},
        {COLOR_CURVE_Y4, '4'},
        {COLOR_GREY_MED, 'a'},
        {COLOR_GREY_TICK, 't'},
        {COLOR_GREY_DARK, 'g'},
    };
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++)
        if (GraphProbe_Rgb565(k[i].rgb) == c) return k[i].ch;
    if (c == GRAPH_PROBE_SHADE) return 's';
    if (c == GRAPH_PROBE_TRACE) return 'T';
    return '#';
}

/* ---- Geometry ---------------------------------------------------------------- */

static const GraphState_t *gs(void) { return Graph_GetState(); }

double GraphProbe_ColF(double x) { return (x - gs()->x_min) / (gs()->x_max - gs()->x_min) * (W - 1); }
double GraphProbe_RowF(double y) { return (gs()->y_max - y) / (gs()->y_max - gs()->y_min) * (H - 1); }
double GraphProbe_X(int col) { return gs()->x_min + (double)col / (W - 1) * (gs()->x_max - gs()->x_min); }
double GraphProbe_Y(int row) { return gs()->y_max - (double)row / (H - 1) * (gs()->y_max - gs()->y_min); }
double GraphProbe_DotWidth(void) { return (gs()->x_max - gs()->x_min) / (W - 1); }
double GraphProbe_DotHeight(void) { return (gs()->y_max - gs()->y_min) / (H - 1); }

/* The nearest dot, kept in a range an int holds: far off is just off. */
static int nearest(double v)
{
    if (!(v > -1000.0)) return -1000;
    if (v > 100000.0) return 100000;
    return (int)floor(v + 0.5);
}

int GraphProbe_Col(double x) { return nearest(GraphProbe_ColF(x)); }
int GraphProbe_Row(double y) { return nearest(GraphProbe_RowF(y)); }

/* The dots nearest v: one, or both when v is halfway (rounding either way
 * is right). Returns how many. */
static int candidates(double v, int out[2])
{
    out[0]      = nearest(v);
    double frac = v - floor(v);
    if (fabs(frac - 0.5) < 1e-6) {
        out[0] = (int)floor(v);
        out[1] = out[0] + 1;
        return 2;
    }
    return 1;
}

/* ---- Building layers ----------------------------------------------------------- */

static Layer *layer_new(uint16_t color, int rank, const char *fmt, const char *arg)
{
    TEST_ASSERT_LESS_THAN_INT_MESSAGE(MAX_LAYERS, s_nlayers, "graph_probe: too many layers");
    Layer *L = &s_layers[s_nlayers++];
    memset(L->px, 0, sizeof L->px);
    snprintf(L->name, sizeof L->name, fmt, arg);
    L->color   = color;
    L->rank    = rank;
    L->overlay = rank >= RANK_OVERLAYS;
    L->any     = false;
    return L;
}

static Layer *drawing_new(uint16_t color, const char *name)
{
    return layer_new(color, s_next_drawing_rank++, "%s", name);
}

static void mark(Layer *L, int c, int r, uint8_t how)
{
    if (c >= 0 && c < W && r >= 0 && r < H) L->px[r][c] |= (uint8_t)(how | MAY);
}

/* A dot at fractional position (cf, rf): MUST when its nearest dot is
 * certain, MAY on each candidate when it is halfway between two. */
static void dot(Layer *L, double cf, double rf)
{
    int cs[2], rs[2];
    int nc = candidates(cf, cs), nr = candidates(rf, rs);
    for (int i = 0; i < nc; i++)
        for (int j = 0; j < nr; j++)
            mark(L, cs[i], rs[j], nc * nr == 1 ? MUST : MAY);
}

/* Liang-Barsky: clip the segment to [x0,x1] × [y0,y1]. False if it misses. */
static bool clip(double *a0, double *b0, double *a1, double *b1,
                 double x0, double y0, double x1, double y1)
{
    double t0 = 0.0, t1 = 1.0, dx = *a1 - *a0, dy = *b1 - *b0;
    double p[4] = {-dx, dx, -dy, dy};
    double q[4] = {*a0 - x0, x1 - *a0, *b0 - y0, y1 - *b0};
    for (int i = 0; i < 4; i++) {
        if (p[i] == 0.0) {
            if (q[i] < 0.0) return false;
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
    double sa = *a0, sb = *b0;
    *a0 = sa + t0 * dx;
    *b0 = sb + t0 * dy;
    *a1 = sa + t1 * dx;
    *b1 = sb + t1 * dy;
    return true;
}

static double dist_to_segment(double x, double y, double a0, double b0, double a1, double b1)
{
    double dx = a1 - a0, dy = b1 - b0, len2 = dx * dx + dy * dy;
    double t = len2 > 0.0 ? ((x - a0) * dx + (y - b0) * dy) / len2 : 0.0;
    if (t < 0.0) t = 0.0;
    if (t > 1.0) t = 1.0;
    return hypot(x - (a0 + t * dx), y - (b0 + t * dy));
}

/* The line from (c0, r0) to (c1, r1) must be unbroken where it is on screen
 * (checked by segment_unbroken); it marks no pixels itself. */
static void unbroken(Layer *L, double c0, double r0, double c1, double r1)
{
    double a0 = c0, b0 = r0, a1 = c1, b1 = r1;
    if (!clip(&a0, &b0, &a1, &b1, 0.0, 0.0, W - 1.0, H - 1.0)) return;
    TEST_ASSERT_LESS_THAN_INT_MESSAGE(MAX_SEGS, s_nsegs, "graph_probe: too many segments");
    s_segs[s_nsegs++] = (Seg){(int)(L - s_layers), a0, b0, a1, b1};
}

/* A line between two dot positions, either end possibly far off screen: its
 * dots MAY be within LINE_SLACK of it, and it must be unbroken on screen. */
static void segment(Layer *L, double c0, double r0, double c1, double r1)
{
    if (!isfinite(c0) || !isfinite(r0) || !isfinite(c1) || !isfinite(r1)) return;
    double a0 = c0, b0 = r0, a1 = c1, b1 = r1;
    if (!clip(&a0, &b0, &a1, &b1, -3.0, -3.0, W + 2.0, H + 2.0)) return;
    int cmin = (int)floor(fmin(a0, a1) - LINE_SLACK), cmax = (int)ceil(fmax(a0, a1) + LINE_SLACK);
    int rmin = (int)floor(fmin(b0, b1) - LINE_SLACK), rmax = (int)ceil(fmax(b0, b1) + LINE_SLACK);
    for (int r = rmin; r <= rmax; r++)
        for (int c = cmin; c <= cmax; c++)
            if (dist_to_segment(c, r, a0, b0, a1, b1) <= LINE_SLACK) mark(L, c, r, MAY);

    unbroken(L, c0, r0, c1, r1);
}

/* Samples along a curve: (cf, rf) when the curve is defined there. The pen
 * joins each to the last in Connected; a gap (undefined) lifts it. */
typedef struct {
    bool   down;
    double c, r;
} Pen;

static void pen_to(Layer *L, Pen *p, bool defined, double cf, double rf, bool connected)
{
    if (!defined || !isfinite(cf) || !isfinite(rf)) {
        p->down = false;
        return;
    }
    dot(L, cf, rf);
    if (connected && p->down) segment(L, p->c, p->r, cf, rf);
    *p = (Pen){true, cf, rf};
}

/* A function sampled at columns from..to, every step-th, starting at from. */
static void function_layer(Layer *L, GraphProbeFn f, int from, int to, int step, bool connected)
{
    Pen p = {false, 0, 0};
    for (int c = from; c <= to; c += step) {
        double y = f(GraphProbe_X(c));
        pen_to(L, &p, isfinite(y), c, GraphProbe_RowF(y), connected);
    }
}

static int xres_step(void)
{
    int step = (int)gs()->x_res;
    return step < 1 ? 1 : step;
}

/* ---- Public: the expected picture ------------------------------------------------ */

/* Where the scale marks fall (columns for X, rows for Y): at the multiples
 * of Xscl (Yscl) in the window; with more multiples than dots, on every
 * dot (p. 3-7). How many were written to @p at. */
static int scale_marks(bool x, double *at)
{
    const GraphState_t *g  = gs();
    double              lo = x ? g->x_min : g->y_min, hi = x ? g->x_max : g->y_max;
    double              scl = x ? g->x_scl : g->y_scl, eps = 1e-9;
    int                 dots = x ? W : H, n = 0;
    if (!(scl > 0.0)) return 0;
    if ((hi - lo) / scl >= dots) {
        for (n = 0; n < dots; n++)
            at[n] = n;
        return n;
    }
    for (double k = ceil(lo / scl - eps); k * scl <= hi + eps * scl && n < W; k++)
        at[n++] = x ? GraphProbe_ColF(k * scl) : GraphProbe_RowF(k * scl);
    return n;
}

void GraphProbe_Begin(void)
{
    s_nlayers           = 0;
    s_nsegs             = 0;
    s_next_drawing_rank = RANK_DRAWINGS;
    s_next_overlay_rank = RANK_OVERLAYS;

    Layer *bg = layer_new(GRAPH_PROBE_BLACK, RANK_BACKGROUND, "%s", "background");
    memset(bg->px, MUST | MAY, sizeof bg->px);

    const GraphState_t *g = gs();

    double cols[W], rows[W];
    int    nc = scale_marks(true, cols), nr = scale_marks(false, rows);

    if (g->grid_on) {
        Layer *L = layer_new(GraphProbe_Rgb565(COLOR_GREY_DARK), RANK_GRID, "%s", "grid");
        for (int i = 0; i < nc; i++)
            for (int j = 0; j < nr; j++)
                dot(L, cols[i], rows[j]);
    }

    bool   x_axis = g->y_min <= 0.0 && g->y_max >= 0.0;
    bool   y_axis = g->x_min <= 0.0 && g->x_max >= 0.0;
    Layer *axes   = layer_new(GraphProbe_Rgb565(COLOR_GREY_MED), RANK_AXES, "%s", "axes");
    if (x_axis) {
        double rf = GraphProbe_RowF(0.0);
        for (int c = 0; c < W; c++)
            dot(axes, c, rf);
        unbroken(axes, 0, rf, W - 1, rf);
    }
    if (y_axis) {
        double cf = GraphProbe_ColF(0.0);
        for (int r = 0; r < H; r++)
            dot(axes, cf, r);
        unbroken(axes, cf, 0, cf, H - 1);
    }

    Layer *ticks = layer_new(GraphProbe_Rgb565(COLOR_GREY_TICK), RANK_TICKS, "%s", "tick marks");
    if (x_axis) {
        double rf = GraphProbe_RowF(0.0);
        for (int i = 0; i < nc; i++)
            for (int d = -TICK_ARM; d <= TICK_ARM; d++)
                dot(ticks, cols[i], rf + d);
    }
    if (y_axis) {
        double cf = GraphProbe_ColF(0.0);
        for (int j = 0; j < nr; j++)
            for (int d = -TICK_ARM; d <= TICK_ARM; d++)
                dot(ticks, cf + d, rows[j]);
    }
}

void GraphProbe_ExpectFunction(int slot, GraphProbeFn f)
{
    char name[16];   /* room for any int: GCC's -Wformat-truncation */
    snprintf(name, sizeof name, "Y%d", slot + 1);
    int    rank = gs()->plot_sequential ? RANK_CURVES + slot : RANK_CURVES;
    Layer *L    = layer_new(GraphProbe_CurveColor(slot), rank, "%s", name);
    function_layer(L, f, 0, W - 1, xres_step(), gs()->plot_connected);
}

void GraphProbe_ExpectParametric(int pair, GraphProbeFn fx, GraphProbeFn fy)
{
    char name[32];   /* room for any int: GCC's -Wformat-truncation */
    snprintf(name, sizeof name, "X%dT,Y%dT", pair + 1, pair + 1);
    const GraphState_t *g    = gs();
    int                 rank = g->plot_sequential ? RANK_CURVES + pair : RANK_CURVES;
    Layer              *L    = layer_new(GraphProbe_CurveColor(pair), rank, "%s", name);
    Pen                 p    = {false, 0, 0};
    TEST_ASSERT_TRUE_MESSAGE(g->t_step > 0.0, "graph_probe: Tstep must be positive");
    for (int i = 0; i < 100000; i++) {
        double t = g->t_min + i * g->t_step;
        if (t > g->t_max + 1e-9 * g->t_step) break;
        double x = fx(t), y = fy(t);
        pen_to(L, &p, isfinite(x) && isfinite(y), GraphProbe_ColF(x), GraphProbe_RowF(y), g->plot_connected);
    }
}

void GraphProbe_ExpectDrawF(GraphProbeFn f, uint16_t color)
{
    function_layer(drawing_new(color, "DrawF"), f, 0, W - 1, xres_step(), gs()->plot_connected);
}

void GraphProbe_ExpectShade(GraphProbeFn lower, GraphProbeFn upper, int res,
                            double xbeg, double xend, uint16_t color)
{
    Layer *L = drawing_new(color, "Shade(");
    if (xbeg > xend) {
        double t = xbeg;
        xbeg     = xend;
        xend     = t;
    }
    int from = GraphProbe_Col(xbeg), to = GraphProbe_Col(xend);
    if (from < 0) from = 0;
    if (to > W - 1) to = W - 1;
    function_layer(L, lower, from, to, 1, gs()->plot_connected);
    function_layer(L, upper, from, to, 1, gs()->plot_connected);
    for (int c = from; c <= to; c++) {
        if (c % res != 0) continue;
        double lo = lower(GraphProbe_X(c)), hi = upper(GraphProbe_X(c));
        if (!isfinite(lo) || !isfinite(hi) || !(lo < hi)) continue;
        int ts[2], bs[2];   /* a boundary halfway between two dots may round either way */
        int nt = candidates(GraphProbe_RowF(hi), ts), nb = candidates(GraphProbe_RowF(lo), bs);
        for (int r = ts[0]; r <= bs[nb - 1]; r++)
            mark(L, c, r, r >= ts[nt - 1] && r <= bs[0] ? MUST : MAY);
    }
}

void GraphProbe_ExpectLinePx(int c1, int r1, int c2, int r2, uint16_t color)
{
    Layer *L = drawing_new(color, "line");
    dot(L, c1, r1);
    dot(L, c2, r2);
    segment(L, c1, r1, c2, r2);
}

void GraphProbe_ExpectLine(double x1, double y1, double x2, double y2, uint16_t color)
{
    Layer *L  = drawing_new(color, "Line(");
    double c1 = GraphProbe_ColF(x1), r1 = GraphProbe_RowF(y1);
    double c2 = GraphProbe_ColF(x2), r2 = GraphProbe_RowF(y2);
    dot(L, c1, r1);
    dot(L, c2, r2);
    segment(L, c1, r1, c2, r2);
}

void GraphProbe_ExpectPoint(double x, double y, uint16_t color)
{
    dot(drawing_new(color, "point"), GraphProbe_ColF(x), GraphProbe_RowF(y));
}

void GraphProbe_ExpectPointPx(int col, int row, uint16_t color)
{
    mark(drawing_new(color, "point"), col, row, MUST);
}

static void cross(Layer *L, int col, int row, int arm)
{
    for (int d = -arm; d <= arm; d++) {
        if (row >= 0 && row < H) mark(L, col + d, row, MUST);
        if (col >= 0 && col < W) mark(L, col, row + d, MUST);
    }
}

void GraphProbe_ExpectCrossPx(int col, int row, int arm, uint16_t color)
{
    cross(drawing_new(color, "mark"), col, row, arm);
}

void GraphProbe_ExpectRectPx(int c0, int r0, int c1, int r1, uint16_t color)
{
    Layer *L = drawing_new(color, "rectangle");
    for (int r = r0 < r1 ? r0 : r1; r <= (r0 < r1 ? r1 : r0); r++)
        for (int c = c0 < c1 ? c0 : c1; c <= (c0 < c1 ? c1 : c0); c++)
            mark(L, c, r, MUST);
}

static void box(Layer *L, int c0, int r0, int c1, int r1)
{
    int cl = c0 < c1 ? c0 : c1, ch = c0 < c1 ? c1 : c0;
    int rl = r0 < r1 ? r0 : r1, rh = r0 < r1 ? r1 : r0;
    for (int c = cl; c <= ch; c++) {
        mark(L, c, rl, MUST);
        mark(L, c, rh, MUST);
    }
    for (int r = rl; r <= rh; r++) {
        mark(L, cl, r, MUST);
        mark(L, ch, r, MUST);
    }
}

void GraphProbe_ExpectBoxPx(int c0, int r0, int c1, int r1, uint16_t color)
{
    box(drawing_new(color, "box"), c0, r0, c1, r1);
}

void GraphProbe_ExpectCursorPx(int col, int row, int arm, uint16_t color)
{
    cross(layer_new(color, s_next_overlay_rank++, "%s", "cursor"), col, row, arm);
}

void GraphProbe_ExpectOverlayBoxPx(int c0, int r0, int c1, int r1, uint16_t color)
{
    box(layer_new(color, s_next_overlay_rank++, "%s", "ZOOM box"), c0, r0, c1, r1);
}

void GraphProbe_ExpectOverlayLinePx(int c1, int r1, int c2, int r2, uint16_t color)
{
    Layer *L = layer_new(color, s_next_overlay_rank++, "%s", "line preview");
    dot(L, c1, r1);
    dot(L, c2, r2);
    segment(L, c1, r1, c2, r2);
}

/* ---- Checking ---------------------------------------------------------------------- */

typedef struct {
    bool            screen;
    const uint16_t *frame;   /* NULL: the screen */
} Source;

static uint16_t pixel(const Source *s, int c, int r)
{
    return s->frame ? s->frame[r * W + c] : UiTest_Pixel(c, r);
}

static bool active(const Layer *L, const Source *s) { return s->screen || !L->overlay; }

/* The rank of the topmost layer that must colour (c, r). */
static int top_must_rank(const Source *s, int c, int r)
{
    int top = -1;
    for (int i = 0; i < s_nlayers; i++)
        if (active(&s_layers[i], s) && (s_layers[i].px[r][c] & MUST) && s_layers[i].rank > top)
            top = s_layers[i].rank;
    return top;
}

/* Whether layer i (or none, -1) explains colour a at (c, r). */
static bool explained(const Source *s, int c, int r, uint16_t a, int except)
{
    int top = top_must_rank(s, c, r);
    for (int i = 0; i < s_nlayers; i++) {
        const Layer *L = &s_layers[i];
        if (i == except || !active(L, s) || !(L->px[r][c] & MAY) || L->rank < top) continue;
        if (L->any || L->color == a) return true;
    }
    return false;
}

/* What the expected picture shows at (c, r): the top MUST layer's colour
 * character, or '+' if a layer above it may show something else. */
static char expected_char(const Source *s, int c, int r)
{
    int  top = top_must_rank(s, c, r);
    char ch  = '.';
    bool alt = false;
    for (int i = 0; i < s_nlayers; i++) {
        const Layer *L = &s_layers[i];
        if (!active(L, s) || !(L->px[r][c] & MAY) || L->rank < top) continue;
        if ((L->px[r][c] & MUST) && L->rank == top) ch = L->any ? '*' : color_char(L->color);
        else alt = true;
    }
    return alt ? '+' : ch;
}

static void print_layers_at(const Source *s, int c, int r)
{
    printf("  layers here:");
    for (int i = 0; i < s_nlayers; i++) {
        const Layer *L = &s_layers[i];
        if (!active(L, s) || !L->px[r][c]) continue;
        printf(" %s (%s, %c)", L->name, (L->px[r][c] & MUST) ? "must" : "may",
               L->any ? '*' : color_char(L->color));
    }
    printf("\n");
}

static void print_maps(const Source *s, int c0, int r0)
{
    const int HW = 30, HH = 10;
    printf("  actual%*s expected   (column %d-%d, row %d-%d; . black, a axis, t tick, g grid,\n"
           "  1-4 Y1-Y4 colour, s shade, T trace cursor, # other, + either, * any)\n",
           2 * HW - 5, "", c0 - HW, c0 + HW, r0 - HH, r0 + HH);
    for (int r = r0 - HH; r <= r0 + HH; r++) {
        if (r < 0 || r >= H) continue;
        printf("  ");
        for (int c = c0 - HW; c <= c0 + HW; c++)
            putchar(c < 0 || c >= W ? ' ' : (c == c0 && r == r0) ? '@'
                                                                 : color_char(pixel(s, c, r)));
        printf("  ");
        for (int c = c0 - HW; c <= c0 + HW; c++)
            putchar(c < 0 || c >= W ? ' ' : (c == c0 && r == r0) ? '@'
                                                                 : expected_char(s, c, r));
        printf("%s\n", r == r0 ? "  <" : "");
    }
}

static void dump_ppm(const Source *s, const char *what)
{
    const char *dir = getenv("GRAPH_PROBE_DUMP");
    if (dir == NULL || dir[0] == '\0') return;
    char   safe[64];
    size_t n = 0;
    for (const char *p = what; *p && n < sizeof safe - 1; p++)
        safe[n++] = (char)((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') ? *p : '_');
    safe[n] = '\0';
    for (int kind = 0; kind < 2; kind++) {
        char path[512];
        snprintf(path, sizeof path, "%s/%s.%s.ppm", dir, safe, kind ? "expected" : "actual");
        FILE *f = fopen(path, "wb");
        if (f == NULL) continue;
        fprintf(f, "P6\n%d %d\n255\n", W, H);
        for (int r = 0; r < H; r++)
            for (int c = 0; c < W; c++) {
                uint16_t v = pixel(s, c, r);
                if (kind) {
                    int top = top_must_rank(s, c, r);
                    for (int i = 0; i < s_nlayers; i++)
                        if (active(&s_layers[i], s) && (s_layers[i].px[r][c] & MUST) && s_layers[i].rank == top)
                            v = s_layers[i].color;
                }
                unsigned char rgb[3] = {(unsigned char)((v >> 8) & 0xF8), (unsigned char)((v >> 3) & 0xFC),
                                        (unsigned char)((v << 3) & 0xF8)};
                fwrite(rgb, 1, 3, f);
            }
        fclose(f);
        printf("  wrote %s\n", path);
    }
}

/* Every point along a segment has a pixel of its layer's colour within one
 * dot, or one another layer explains. Returns false at the first gap. */
static bool segment_unbroken(const Source *s, const Seg *g, int *gc, int *gr)
{
    const Layer *L   = &s_layers[g->layer];
    double       len = hypot(g->c1 - g->c0, g->r1 - g->r0);
    int          n   = (int)ceil(len * 4.0) + 1;
    for (int k = 0; k <= n; k++) {
        double t = n ? (double)k / n : 0.0;
        int    c = nearest(g->c0 + t * (g->c1 - g->c0)), r = nearest(g->r0 + t * (g->r1 - g->r0));
        bool   found = false;
        for (int dr = -1; dr <= 1 && !found; dr++)
            for (int dc = -1; dc <= 1 && !found; dc++) {
                int cc = c + dc, rr = r + dr;
                if (cc < 0 || cc >= W || rr < 0 || rr >= H) continue;
                uint16_t a = pixel(s, cc, rr);
                found      = a == L->color || (a != GRAPH_PROBE_BLACK && explained(s, cc, rr, a, g->layer));
            }
        if (!found) {
            *gc = c;
            *gr = r;
            return false;
        }
    }
    return true;
}

static void verify(const char *what, bool screen)
{
    Source s = {screen, screen ? NULL : Platform_GraphFrame(PLATFORM_FRAME_IMAGE)};

    int band = -1;   /* the readouts, while one shows */
    if (screen && (GraphProbe_Readout(GRAPH_READOUT_X)[0] || GraphProbe_Readout(GRAPH_READOUT_Y)[0] ||
                   GraphProbe_Readout(GRAPH_READOUT_T)[0])) {
        Layer *L = layer_new(0, RANK_OVERLAYS + 999, "%s", "readouts");
        L->any   = true;
        for (int r = H - READOUT_ROWS; r < H; r++)
            for (int c = 0; c < W; c++)
                L->px[r][c] = MUST | MAY;
        if (GraphProbe_Readout(GRAPH_READOUT_T)[0]) /* its own line, above X */
            for (int r = H - READOUT_ROWS - READOUT_T_ROWS; r < H - READOUT_ROWS; r++)
                for (int c = 0; c < W / 2; c++)
                    L->px[r][c] = MUST | MAY;
        band = s_nlayers - 1;
    }

    int bad = 0, bc = -1, br = -1;
    for (int r = 0; r < H; r++)
        for (int c = 0; c < W; c++)
            if (!explained(&s, c, r, pixel(&s, c, r), -1)) {
                if (bad++ == 0) {
                    bc = c;
                    br = r;
                }
            }

    int gap_seg = -1, gc = 0, gr = 0;
    if (bad == 0)
        for (int i = 0; i < s_nsegs && gap_seg < 0; i++)
            if (active(&s_layers[s_segs[i].layer], &s) && !segment_unbroken(&s, &s_segs[i], &gc, &gr)) gap_seg = i;

    if (bad || gap_seg >= 0) {
        const char *src = screen ? "screen" : "graph image";
        if (bad) {
            printf("\n%s (%s): %d pixel%s wrong. First: column %d, row %d (X=%g, Y=%g) is '%c' 0x%04X\n",
                   what, src, bad, bad == 1 ? "" : "s", bc, br, GraphProbe_X(bc), GraphProbe_Y(br),
                   color_char(pixel(&s, bc, br)), pixel(&s, bc, br));
            print_layers_at(&s, bc, br);
        } else {
            printf("\n%s (%s): %s is broken near column %d, row %d (X=%g, Y=%g)\n", what, src,
                   s_layers[s_segs[gap_seg].layer].name, gc, gr, GraphProbe_X(gc), GraphProbe_Y(gr));
            bc = gc;
            br = gr;
        }
        print_maps(&s, bc, br);
        dump_ppm(&s, what);
    }
    if (band >= 0) s_nlayers--;

    char msg[160];
    if (bad) snprintf(msg, sizeof msg, "%s: %d wrong pixel%s, first at column %d row %d (see map above)", what,
                      bad, bad == 1 ? "" : "s", bc, br);
    else if (gap_seg >= 0) snprintf(msg, sizeof msg, "%s: a line is broken at column %d row %d (see map above)", what, bc, br);
    if (bad || gap_seg >= 0) TEST_FAIL_MESSAGE(msg);
}

void GraphProbe_Verify(const char *what) { verify(what, false); }
void GraphProbe_VerifyScreen(const char *what) { verify(what, true); }

/* ---- Readouts ------------------------------------------------------------------------ */

const char *GraphProbe_Readout(GraphReadout_t which) { return Graph_ReadoutText(which); }

double GraphProbe_ReadoutValue(GraphReadout_t which)
{
    const char *t  = GraphProbe_Readout(which);
    const char *eq = strchr(t, '=');
    if (eq == NULL || eq[1] == '\0') return (double)NAN;
    const char *v      = eq + 1;   /* a digit, '.' or the negation sign */
    bool        number = isdigit((unsigned char)*v) || *v == '.' ||
                         strncmp(v, CALC_SYM_NEG, strlen(CALC_SYM_NEG)) == 0;
    return number ? Calc_NumberTextValue(v) : (double)NAN;
}

void GraphProbe_AssertReadout(GraphReadout_t which, const char *name, double value)
{
    const char *t = GraphProbe_Readout(which);
    char        msg[96];
    snprintf(msg, sizeof msg, "readout \"%s\", expected %s=%.10g", t, name, value);
    size_t n = strlen(name);
    TEST_ASSERT_TRUE_MESSAGE(strncmp(t, name, n) == 0 && t[n] == '=', msg);
    double got = GraphProbe_ReadoutValue(which);
    double a   = fabs(value);
    /* the readout's rounding, and 1e-10 for a value that is 0 in exact maths
     * but a hair off in floating point (sin π) */
    double tol = ((a >= 0.001 && a < 1000.0) ? 5.01e-5 : 5.01e-4 * a) + 1e-10;
    TEST_ASSERT_TRUE_MESSAGE(isfinite(got) && fabs(got - value) <= tol, msg);
}

/* ---- Setting up ------------------------------------------------------------------------ */

void GraphProbe_Reset(void)
{
    UiTest_Start();
    Graph_SetParamMode(false);
    Graph_SetConnectedMode(true);
    Graph_SetSequentialMode(true);
    Graph_SetGridOn(false);
    Graph_SetPolarDisplay(false);
    CalcState_Get()->degrees = false;
    Graph_SetWindow(-10, 10, -10, 10, 1, 1, 1);
    Graph_SetParamWindow(0.0, 2.0 * PI, PI / 30.0);
    ZoomFactors_Set(4.0, 4.0);
    for (uint8_t i = 0; i < GRAPH_NUM_EQ; i++) {
        Graph_GetEquationBuf(i)[0] = '\0';
        Graph_SetEquationEnabled(i, false);
    }
    for (uint8_t i = 0; i < GRAPH_NUM_PARAM; i++) {
        Graph_GetParamEquationXBuf(i)[0] = '\0';
        Graph_GetParamEquationYBuf(i)[0] = '\0';
        Graph_SetParamEnabled(i, false);
    }
    Graph_InvalidateCache();
    Graph_ClearDrawings();
}

void GraphProbe_SetY(int slot, const char *expr)
{
    char *buf = Graph_GetEquationBuf((uint8_t)slot);
    TEST_ASSERT_NOT_NULL(buf);
    snprintf(buf, GRAPH_EQUATION_BUF_LEN, "%s", expr);
    Graph_SetEquationEnabled((uint8_t)slot, expr[0] != '\0');
}

void GraphProbe_SetParam(int pair, const char *x, const char *y)
{
    snprintf(Graph_GetParamEquationXBuf((uint8_t)pair), GRAPH_EQUATION_BUF_LEN, "%s", x);
    snprintf(Graph_GetParamEquationYBuf((uint8_t)pair), GRAPH_EQUATION_BUF_LEN, "%s", y);
    Graph_SetParamEnabled((uint8_t)pair, true);
}
