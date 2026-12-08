/**
 * @file    graph.c
 * @brief   Graphing subsystem — renders Y= equations using LVGL canvas.
 */
#include "graph.h"
/* Note: app_common.h is included transitively via graph.h */
#include "graph_coord.h"
#include "graph_draw.h"
#include "graph_raster.h"
#include "ui_palette.h"
#include "ui_busy.h"
#include "calc_engine.h"
#include "calculator_core.h"
#include "lvgl.h"
#include "graph_ui.h"
#include "graph_ui_range.h"
#include "ui_graph_zoom.h"
#include "calc_state.h"
#include "platform.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

/*---------------------------------------------------------------------------
 * Graph state — owned here; external access via Graph_GetState() / setters
 *--------------------------------------------------------------------------*/

/* Sole definition; all external access goes through Graph_GetState() and the
 * write accessors declared in graph.h. */
static GraphState_t graph_state = {
    .equations       = {{0}},
    .x_min           = -10.0,
    .x_max           = 10.0,
    .y_min           = -10.0,
    .y_max           = 10.0,
    .x_scl           = 1.0,
    .y_scl           = 1.0,
    .x_res           = 1.0,
    .active          = false,
    .t_min           = 0.0,
    .t_max           = 2.0 * CALC_PI_VALUE,   /* 2π */
    .t_step          = CALC_PI_VALUE / 30.0,  /* π/30 */
    .param_mode      = false,
    .plot_connected  = true,
    .plot_sequential = true,
};

/*---------------------------------------------------------------------------
 * Graph state accessor implementations
 *--------------------------------------------------------------------------*/

const GraphState_t *Graph_GetState(void) { return &graph_state; }

void Graph_SetEquationEnabled(uint8_t idx, bool enabled)
{
    if (idx < GRAPH_NUM_EQ) graph_state.enabled[idx] = enabled;
}

void Graph_SetWindow(double xmin, double xmax, double ymin, double ymax,
                     double xscl, double yscl, double xres)
{
    graph_state.x_min = xmin;
    graph_state.x_max = xmax;
    graph_state.y_min = ymin;
    graph_state.y_max = ymax;
    graph_state.x_scl = xscl;
    graph_state.y_scl = yscl;
    graph_state.x_res = xres;
}

void Graph_SetParamEnabled(uint8_t idx, bool enabled)
{
    if (idx < GRAPH_NUM_PARAM) graph_state.param_enabled[idx] = enabled;
}

void Graph_SetParamWindow(double tmin, double tmax, double tstep)
{
    graph_state.t_min  = tmin;
    graph_state.t_max  = tmax;
    graph_state.t_step = tstep;
}

void Graph_SetParamMode(bool param) { graph_state.param_mode = param; }
void Graph_SetConnectedMode(bool connected) { graph_state.plot_connected = connected; }
void Graph_SetSequentialMode(bool sequential) { graph_state.plot_sequential = sequential; }
void Graph_SetGridOn(bool on) { graph_state.grid_on = on; }
void Graph_SetPolarDisplay(bool polar) { graph_state.polar_display = polar; }
void Graph_SetActive(bool active) { graph_state.active = active; }

char *Graph_GetEquationBuf(uint8_t idx)
{
    if (idx < GRAPH_NUM_EQ) return graph_state.equations[idx];
    return NULL;
}

char *Graph_GetParamEquationXBuf(uint8_t pair)
{
    if (pair < GRAPH_NUM_PARAM) return graph_state.param_x[pair];
    return NULL;
}

char *Graph_GetParamEquationYBuf(uint8_t pair)
{
    if (pair < GRAPH_NUM_PARAM) return graph_state.param_y[pair];
    return NULL;
}

/*---------------------------------------------------------------------------
 * Cursor state instances and accessor implementations
 *--------------------------------------------------------------------------*/

static TraceState_t      s_trace = {0};
static FreeCursorState_t s_free  = {0};
static ZBoxState_t       s_zbox  = {.px = GRAPH_W / 2, .py = GRAPH_H / 2};

const TraceState_t *Graph_GetTraceState(void) { return &s_trace; }
void                Graph_SetTraceX(double x) { s_trace.x = x; }
void                Graph_SetTraceEqIdx(uint8_t idx) { s_trace.eq_idx = idx; }

const FreeCursorState_t *Graph_GetFreeCursorState(void) { return &s_free; }
void                     Graph_SetFreeCursorPos(double x, double y)
{
    s_free.x_math = x;
    s_free.y_math = y;
}
void Graph_SetFreeCursorVisible(bool v) { s_free.cursor_visible = v; }

const ZBoxState_t *Graph_GetZBoxState(void) { return &s_zbox; }
void               Graph_SetZBoxCursorPos(int32_t px, int32_t py)
{
    s_zbox.px = px;
    s_zbox.py = py;
}
void Graph_SetZBoxCorner1(int32_t px1, int32_t py1)
{
    s_zbox.px1         = px1;
    s_zbox.py1         = py1;
    s_zbox.corner1_set = true;
}
void Graph_ClearZBoxCorner1(void) { s_zbox.corner1_set = false; }
void Graph_ResetZBox(void)
{
    s_zbox.px          = GRAPH_W / 2;
    s_zbox.py          = GRAPH_H / 2;
    s_zbox.corner1_set = false;
}

/*---------------------------------------------------------------------------
 * Private variables
 *--------------------------------------------------------------------------*/

/* Two RGB565 frames from the platform. The graph image is the graph itself:
 * the plot and everything drawn on it (DRAW, STAT DRAW), no cursor. The
 * canvas is what the screen shows: the image, with a cursor drawn on it. */
#define graph_buf   (Platform_GraphFrame(PLATFORM_FRAME_PLOT))
#define graph_image (Platform_GraphFrame(PLATFORM_FRAME_IMAGE))
#define FRAME_BYTES ((size_t)GRAPH_W * GRAPH_H * sizeof(uint16_t))

/* "Smart Graph" (guidebook p. 3-8): what a plot depends on. GRAPH replots
 * only when one of these has changed since the image was plotted (or after
 * ClrDraw); otherwise it shows the image, drawings and all. */
typedef struct {
    GraphState_t gs;                    /* Y=, selection, RANGE, graph MODE rows */
    bool         degrees;               /* MODE: Rad/Deg changes trig functions */
    uint32_t     vars_used;             /* bit v: variable v appears in a function */
    double       vars[CALC_VAR_COUNT];  /* their values (others not compared) */
} PlotInputs_t;

static PlotInputs_t s_plotted;     /* the inputs graph_image was plotted from */
static PlotInputs_t s_now;         /* scratch: static, it's 1 KB */
static bool         s_image_valid; /* false: never plotted, or ClrDraw */


static lv_obj_t *graph_screen = NULL;
static lv_obj_t *graph_canvas = NULL;
static lv_obj_t *graph_lbl_x  = NULL;  /* X= readout, bottom-left of canvas */
static lv_obj_t *graph_lbl_y  = NULL;  /* Y= readout, bottom-right of canvas */
static lv_obj_t *graph_lbl_t  = NULL;  /* T= readout, bottom-center (param mode) */

/* Set a coordinate readout; an empty one is hidden, because its
 * half-transparent background would still dim whatever is under it. */
static void readout_set(lv_obj_t *lbl, const char *text)
{
    lv_label_set_text(lbl, text);
    if (text[0] == '\0') lv_obj_add_flag(lbl, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_clear_flag(lbl, LV_OBJ_FLAG_HIDDEN);
}

/* A function's text parsed once, for evaluating at every column or T step. */
typedef struct {
    ParsedExpr_t parsed;
    char         text[64];   /* what was parsed */
    bool         valid;
} ParseCache_t;

static ParseCache_t eq_cache[GRAPH_NUM_EQ];
static ParseCache_t param_cache_x[GRAPH_NUM_PARAM];
static ParseCache_t param_cache_y[GRAPH_NUM_PARAM];

/* Why the graph wasn't drawn (Graph_TakePlotError); err CALC_OK: it was. */
static GraphPlotError_t s_plot_error;

/*---------------------------------------------------------------------------
 * Private helpers
 *--------------------------------------------------------------------------*/


/* The dots (columns for X, rows for Y) at the multiples of the scale in
 * the window: first = ceil(lo/scl), last = floor(hi/scl), counted, not
 * added up, so no rounding drifts in. A hair of slack keeps an edge that
 * is a multiple (Xmax = 10, Xscl = 1). With more multiples than dots, every
 * dot has one (and counting them could take forever). Returns how many
 * were written to @p out (at most GRAPH_W). */
#define SCALE_SLACK 1e-9
static int scale_dots(const GraphState_t *g, bool x, int32_t *out)
{
    double lo = x ? g->x_min : g->y_min, hi = x ? g->x_max : g->y_max, scl = x ? g->x_scl : g->y_scl;
    int    dots = x ? GRAPH_W : GRAPH_H, n = 0;
    if (!(scl > 0.0)) return 0;
    if ((hi - lo) / scl >= dots) {
        for (n = 0; n < dots; n++)
            out[n] = n;
        return n;
    }
    for (double k = ceil(lo / scl - SCALE_SLACK); k * scl <= hi + SCALE_SLACK * scl && n < GRAPH_W; k++)
        out[n++] = x ? graph_coord_math_x_to_px(g, k * scl) : graph_coord_math_y_to_px(g, k * scl);
    return n;
}

/**
 * @brief Draws the X and Y axes if they fall within the current window.
 */
static void draw_axes(void)
{
    uint16_t axis_px = lv_color_to_u16(lv_color_hex(COLOR_GREY_MED));
    if (graph_state.x_min <= 0.0 && graph_state.x_max >= 0.0) {   /* Y axis: X = 0 */
        int32_t px = graph_coord_math_x_to_px(&graph_state, 0.0);
        GraphRaster_Line(graph_buf, px, 0, px, GRAPH_H - 1, axis_px);
    }
    if (graph_state.y_min <= 0.0 && graph_state.y_max >= 0.0) {   /* X axis: Y = 0 */
        int32_t py = graph_coord_math_y_to_px(&graph_state, 0.0);
        GraphRaster_Line(graph_buf, 0, py, GRAPH_W - 1, py, axis_px);
    }
}

/**
 * @brief Draws grid dots at every (Xscl, Yscl) intersection (MODE Grid On).
 */
static void draw_grid(void)
{
    const GraphState_t *g       = &graph_state;
    uint16_t            grid_px = lv_color_to_u16(lv_color_hex(COLOR_GREY_DARK));
    static int32_t      cols[GRAPH_W], rows[GRAPH_W];   /* off the task stack */
    int                 nc = scale_dots(g, true, cols), nr = scale_dots(g, false, rows);
    for (int j = 0; j < nr; j++)
        for (int i = 0; i < nc; i++)
            GraphRaster_Pixel(graph_buf, cols[i], rows[j], grid_px);
}

/**
 * @brief Draws tick marks on the axes at every Xscl and Yscl; a scale of 0
 *        has none (p. 3-7).
 */
static void draw_ticks(void)
{
    const GraphState_t *g        = &graph_state;
    uint16_t            tick_px  = lv_color_to_u16(lv_color_hex(COLOR_GREY_TICK));
    const int32_t       TICK_LEN = 3;
    static int32_t      at[GRAPH_W];

    if (g->y_min <= 0.0 && g->y_max >= 0.0) {
        int32_t py = graph_coord_math_y_to_px(g, 0.0);
        int     n  = scale_dots(g, true, at);
        for (int i = 0; i < n; i++)
            GraphRaster_Line(graph_buf, at[i], py - TICK_LEN, at[i], py + TICK_LEN, tick_px);
    }
    if (g->x_min <= 0.0 && g->x_max >= 0.0) {
        int32_t px = graph_coord_math_x_to_px(g, 0.0);
        int     n  = scale_dots(g, false, at);
        for (int j = 0; j < n; j++)
            GraphRaster_Line(graph_buf, px - TICK_LEN, at[j], px + TICK_LEN, at[j], tick_px);
    }
}

/**
 * @brief Formats a graph coordinate value for the on-screen readout.
 *
 * Guarantees the output string is at most 10 characters, so the full
 * "X=<value>" or "Y=<value>" label never exceeds 12 chars (144 px at
 * 12 px/char with JetBrains Mono 20) and cannot overlap the sibling label.
 *
 * Strategy:
 *   |val| in [0.001, 1000)  →  "%.4f" with trailing-zero trim  (max 9 chars)
 *   everything else         →  "%.3e" with leading-zero stripped from exponent
 *                              (max 10 chars, e.g. "-1.490e+38")
 */
static void format_graph_coord(double val, char *buf, size_t len)
{
    if (val == 0.0) {
        snprintf(buf, len, "0");
        return;
    }

    double absval = fabs(val);

    if (absval >= 0.001 && absval < 1000.0) {
        /* Near-integer: no decimal point needed */
        double rounded = round(val);
        if (fabs(val - rounded) < 5e-5) {
            snprintf(buf, len, "%d", (int)rounded);
            return;
        }
        snprintf(buf, len, "%.4f", val);
        char *dot = strchr(buf, '.');
        if (dot != NULL) {
            char *end = buf + strlen(buf) - 1;
            while (end > dot && *end == '0')
                *end-- = '\0';
            if (*end == '.') *end = '\0';
        }
    } else {
        snprintf(buf, len, "%.3e", val);
        /* Strip leading zero from exponent: "e+08" → "e+8", "e-08" → "e-8" */
        char *e = strchr(buf, 'e');
        if (e != NULL && (e[1] == '+' || e[1] == '-') && e[2] == '0' && e[3] != '\0')
            memmove(&e[2], &e[3], strlen(&e[3]) + 1);
    }
}


/**
 * @brief Clears the canvas to black and draws grid, axes, and ticks.
 *        Called before plot_functions() or plot_parametric().
 */
static void graph_render_setup(void)
{
    lv_canvas_fill_bg(graph_canvas, lv_color_hex(COLOR_BLACK), LV_OPA_COVER);
    if (graph_state.grid_on) draw_grid();
    draw_axes();
    draw_ticks();
}

/*---------------------------------------------------------------------------
 * Render helpers (static — used only by plot_functions / plot_parametric)
 *--------------------------------------------------------------------------*/

/* Parse @p text into @p c unless it already holds that text parsed. CALC_OK,
 * or the parse error (c->parsed.error_offset says where). */
static CalcError_t parse_cached(ParseCache_t *c, const char *text, bool param_mode)
{
    if (c->valid && strncmp(text, c->text, sizeof(c->text)) == 0) return CALC_OK;
    CalcError_t err = Calc_Parse(CalcState_Get(), text, param_mode, &c->parsed);
    c->valid        = err == CALC_OK;
    if (c->valid) snprintf(c->text, sizeof(c->text), "%s", text);
    return err;
}

static bool ensure_eq_postfix(uint8_t eq)
{
    return parse_cached(&eq_cache[eq], graph_state.equations[eq], false) == CALC_OK;
}

static bool ensure_param_postfix(uint8_t p)
{
    return parse_cached(&param_cache_x[p], graph_state.param_x[p], true) == CALC_OK &&
           parse_cached(&param_cache_y[p], graph_state.param_y[p], true) == CALC_OK;
}

/* Stop graphing with @p err (p. 1-26); Goto Error opens @p row of the Y=
 * editor at @p offset, or there is no Goto when row is -1. */
static bool plot_fail(CalcError_t err, int8_t row, uint16_t offset)
{
    s_plot_error = (GraphPlotError_t){.err = err, .row = row, .offset = offset};
    return false;
}

/* Errors 01-04 only leave a point undefined (p. B-4); any other stops graphing. */
static bool stops_graphing(CalcError_t err)
{
    return err != CALC_OK && err != CALC_ERR_RESULT_OVERFLOW && err != CALC_ERR_DIV_ZERO &&
           err != CALC_ERR_IMAGINARY && err != CALC_ERR_DOMAIN;
}

/* Evaluate @p f once, at Xmin (Tmin): the error that stops graphing it, if
 * any, with its byte in @p offset. */
static CalcError_t first_eval_error(const ParsedExpr_t *f, uint16_t *offset)
{
    CalcResult_t r = Calc_Eval(CalcState_Get(), f, graph_state.x_min, graph_state.t_min);
    *offset        = r.error_offset;
    return stops_graphing(r.error) ? r.error : CALC_OK;
}

/* Parse @p text into @p c, then evaluate it once, at Xmin (Tmin): some syntax
 * errors (2+*X) only show when evaluated, and errors 05-08 don't depend on X.
 * CALC_OK, or the error that stops graphing and its byte in @p offset. */
static CalcError_t check_function(ParseCache_t *c, const char *text, bool param_mode,
                                  uint16_t *offset)
{
    CalcError_t err = parse_cached(c, text, param_mode);
    *offset         = err == CALC_OK ? 0 : c->parsed.error_offset;
    if (err != CALC_OK) return err;
    return first_eval_error(&c->parsed, offset);
}

CalcError_t Graph_ParseFunction(const char *text, ParsedExpr_t *out)
{
    uint16_t    offset;
    CalcError_t err = Calc_Parse(CalcState_Get(), text, false, out);
    return err != CALC_OK ? err : first_eval_error(out, &offset);
}

/* Check every selected function, first to last; the first in error stops
 * graphing (p. 1-26). In Param, each pair's X then Y, rows of the parametric
 * Y= editor: X1t, Y1t, X2t... */
static bool check_selected(void)
{
    uint16_t    offset;
    CalcError_t err;
    if (!graph_state.param_mode) {
        for (uint8_t eq = 0; eq < GRAPH_NUM_EQ; eq++) {
            if (graph_state.equations[eq][0] == '\0' || !graph_state.enabled[eq]) continue;
            err = check_function(&eq_cache[eq], graph_state.equations[eq], false, &offset);
            if (err != CALC_OK) return plot_fail(err, (int8_t)eq, offset);
        }
        return true;
    }
    for (uint8_t p = 0; p < GRAPH_NUM_PARAM; p++) {
        if (graph_state.param_x[p][0] == '\0' || graph_state.param_y[p][0] == '\0' ||
            !graph_state.param_enabled[p])
            continue;
        err = check_function(&param_cache_x[p], graph_state.param_x[p], true, &offset);
        if (err != CALC_OK) return plot_fail(err, (int8_t)(2 * p), offset);
        err = check_function(&param_cache_y[p], graph_state.param_y[p], true, &offset);
        if (err != CALC_OK) return plot_fail(err, (int8_t)(2 * p + 1), offset);
    }
    return true;
}

/* Evaluate parametric pair p at T = t and plot it with @p pen. */
static void plot_param_sample(uint8_t p, double t, uint16_t color, GraphPen_t *pen)
{
    CalcContext_t *ctx     = CalcState_Get();
    CalcResult_t   rx      = Calc_Eval(ctx, &param_cache_x[p].parsed, ctx->vars['X' - 'A'], t);
    CalcResult_t   ry      = Calc_Eval(ctx, &param_cache_y[p].parsed, ctx->vars['X' - 'A'], t);
    bool           defined = rx.error == CALC_OK && ry.error == CALC_OK && isfinite(rx.value) && isfinite(ry.value);
    GraphPen_To(graph_buf, pen, defined,
                defined ? graph_coord_math_x_to_px(&graph_state, rx.value) : 0,
                defined ? graph_coord_math_y_to_px(&graph_state, ry.value) : 0,
                graph_state.plot_connected, color);
}

/* The variables a function's text can read: a capital letter that isn't
 * part of a function name (nDeriv) or a Y= reference (Y followed by a
 * subscript digit), and θ. X (and T in parametric mode) is the plotting
 * variable, not the stored one. Cautious: a letter in [A] or 2E3 counts too,
 * which can only cause a replot that wasn't needed. */
static uint32_t vars_in(const char *s, uint32_t used)
{
    for (size_t i = 0; s[i] != '\0'; i++) {
        unsigned char c    = (unsigned char)s[i];
        unsigned char next = (unsigned char)s[i + 1];
        if (c == 0xCE && next == 0xB8) {   /* θ */
            used |= 1u << CALC_VAR_THETA;
            i++;
            continue;
        }
        if (c < 'A' || c > 'Z') continue;
        bool in_name = (i > 0 && islower((unsigned char)s[i - 1])) || islower(next);
        bool y_ref   = c == 'Y' && next == 0xE2;
        if (!in_name && !y_ref) used |= 1u << (c - 'A');
    }
    return used;
}

static void plot_inputs_capture(PlotInputs_t *p)
{
    const CalcContext_t *ctx  = CalcState_Get();
    uint32_t             used = 0;
    p->gs                     = graph_state;
    p->degrees                = ctx->degrees;
    for (int i = 0; i < GRAPH_NUM_EQ; i++)
        used = vars_in(graph_state.equations[i], used);
    for (int i = 0; i < GRAPH_NUM_PARAM; i++)
        used = vars_in(graph_state.param_y[i], vars_in(graph_state.param_x[i], used));
    used &= ~(1u << ('X' - 'A'));
    if (graph_state.param_mode) used &= ~(1u << ('T' - 'A'));
    p->vars_used = used;
    memcpy(p->vars, ctx->vars, sizeof(p->vars));
}

/* Doubles are compared as bits: the same stored value is the same bits. */
static bool same_double(double a, double b) { return memcmp(&a, &b, sizeof a) == 0; }

static bool plot_inputs_equal(const PlotInputs_t *a, const PlotInputs_t *b)
{
    const GraphState_t *g = &a->gs, *h = &b->gs;
    for (int i = 0; i < GRAPH_NUM_EQ; i++)
        if (strcmp(g->equations[i], h->equations[i]) != 0 || g->enabled[i] != h->enabled[i])
            return false;
    for (int i = 0; i < GRAPH_NUM_PARAM; i++)
        if (strcmp(g->param_x[i], h->param_x[i]) != 0 || strcmp(g->param_y[i], h->param_y[i]) != 0 ||
            g->param_enabled[i] != h->param_enabled[i])
            return false;
    const double gw[] = {g->x_min, g->x_max, g->y_min, g->y_max, g->x_scl, g->y_scl, g->x_res, g->t_min, g->t_max, g->t_step};
    const double hw[] = {h->x_min, h->x_max, h->y_min, h->y_max, h->x_scl, h->y_scl, h->x_res, h->t_min, h->t_max, h->t_step};
    for (size_t i = 0; i < sizeof gw / sizeof gw[0]; i++)
        if (!same_double(gw[i], hw[i])) return false;
    if (g->grid_on != h->grid_on || g->param_mode != h->param_mode ||
        g->plot_connected != h->plot_connected || g->plot_sequential != h->plot_sequential ||
        a->degrees != b->degrees || a->vars_used != b->vars_used)
        return false;
    for (int v = 0; v < CALC_VAR_COUNT; v++)
        if ((a->vars_used >> v & 1u) && !same_double(a->vars[v], b->vars[v])) return false;
    return true;
}

static void plot_functions(void);
static void plot_parametric(void);

/* Bring the graph image up to date: replot if Smart Graph says so. False
 * when there is nothing to show: no canvas yet, or an error that stops
 * graphing (an impossible RANGE, a function that doesn't parse), which
 * Graph_TakePlotError then gives. */
static bool graph_image_update(void)
{
    if (graph_canvas == NULL) return false;
    /* Guidebook p. 5-3: Xmin < Xmax and Ymin < Ymax must hold or ERROR 11 RANGE. */
    if (graph_state.x_min >= graph_state.x_max || graph_state.y_min >= graph_state.y_max)
        return plot_fail(CALC_ERR_RANGE, -1, 0);
    plot_inputs_capture(&s_now);
    if (s_image_valid && plot_inputs_equal(&s_now, &s_plotted)) return true;

    Graph_InvalidateCache();   /* parsing reads the variables' values */
    if (!check_selected()) return false;
    graph_render_setup();
    Busy_Show();   /* over the cleared graph, while it plots (p. 1-6) */
    if (graph_state.param_mode) plot_parametric();
    else plot_functions();
    Busy_Hide();
    memcpy(graph_image, graph_buf, FRAME_BYTES);
    plot_inputs_capture(&s_plotted);   /* after: plotting may store to variables */
    s_image_valid = true;
    return true;
}

/*---------------------------------------------------------------------------
 * Public functions
 *--------------------------------------------------------------------------*/

void Graph_Init(lv_obj_t *parent)
{
    graph_screen = lv_obj_create(parent);
    lv_obj_set_size(graph_screen, GRAPH_W, GRAPH_H);
    lv_obj_set_pos(graph_screen, 0, 0);
    lv_obj_set_style_bg_color(graph_screen, lv_color_hex(COLOR_BLACK), 0);
    lv_obj_set_style_border_width(graph_screen, 0, 0);
    lv_obj_set_style_pad_all(graph_screen, 0, 0);
    lv_obj_add_flag(graph_screen, LV_OBJ_FLAG_HIDDEN);

    /* Canvas — full height from top, no top bar */
    graph_canvas = lv_canvas_create(graph_screen);
    lv_canvas_set_buffer(graph_canvas, graph_buf, GRAPH_W, GRAPH_H,
                         LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(graph_canvas, 0, 0);

    /* X= and Y= coordinate readouts — overlaid side by side at bottom of canvas */
    graph_lbl_x = lv_label_create(graph_screen);
    lv_obj_set_pos(graph_lbl_x, 4, GRAPH_H - 22);
    lv_obj_set_style_text_font(graph_lbl_x, &jetbrains_mono_20, 0);
    lv_obj_set_style_text_color(graph_lbl_x, lv_color_hex(COLOR_WHITE), 0);
    lv_obj_set_style_bg_color(graph_lbl_x, lv_color_hex(COLOR_BLACK), 0);
    lv_obj_set_style_bg_opa(graph_lbl_x, LV_OPA_70, 0);
    lv_obj_set_style_pad_hor(graph_lbl_x, 3, 0);
    readout_set(graph_lbl_x, "");

    graph_lbl_y = lv_label_create(graph_screen);
    lv_obj_set_pos(graph_lbl_y, 160, GRAPH_H - 22);
    lv_obj_set_style_text_font(graph_lbl_y, &jetbrains_mono_20, 0);
    lv_obj_set_style_text_color(graph_lbl_y, lv_color_hex(COLOR_WHITE), 0);
    lv_obj_set_style_bg_color(graph_lbl_y, lv_color_hex(COLOR_BLACK), 0);
    lv_obj_set_style_bg_opa(graph_lbl_y, LV_OPA_70, 0);
    lv_obj_set_style_pad_hor(graph_lbl_y, 3, 0);
    readout_set(graph_lbl_y, "");

    /* T= readout — centred at bottom, shown only in parametric trace mode */
    graph_lbl_t = lv_label_create(graph_screen);
    lv_obj_set_pos(graph_lbl_t, 82, GRAPH_H - 22);
    lv_obj_set_style_text_font(graph_lbl_t, &jetbrains_mono_20, 0);
    lv_obj_set_style_text_color(graph_lbl_t, lv_color_hex(COLOR_WHITE), 0);
    lv_obj_set_style_bg_color(graph_lbl_t, lv_color_hex(COLOR_BLACK), 0);
    lv_obj_set_style_bg_opa(graph_lbl_t, LV_OPA_70, 0);
    lv_obj_set_style_pad_hor(graph_lbl_t, 3, 0);
    readout_set(graph_lbl_t, "");

    /* Default all equations to enabled on first init */
    for (int i = 0; i < GRAPH_NUM_EQ; i++) {
        graph_state.enabled[i] = true;
    }
}

void Graph_Render(void)
{
    if (!graph_image_update()) return;
    memcpy(graph_buf, graph_image, FRAME_BYTES);
    lv_obj_invalidate(graph_canvas);
}

bool Graph_BeginDrawing(void) { return graph_image_update(); }

bool Graph_TakePlotError(GraphPlotError_t *out)
{
    if (s_plot_error.err == CALC_OK) return false;
    *out         = s_plot_error;
    s_plot_error = (GraphPlotError_t){0};
    return true;
}

void Graph_ClearDrawings(void) { s_image_valid = false; }

/* Plot the selected Y= functions on the canvas. */
static void plot_functions(void)
{
    /* One color per Y= slot */
    static const uint32_t eq_palette[GRAPH_NUM_EQ] = {
        COLOR_CURVE_Y1,   /* Y1 — white   */
        COLOR_CURVE_Y2,   /* Y2 — cyan    */
        COLOR_CURVE_Y3,   /* Y3 — yellow  */
        COLOR_CURVE_Y4,   /* Y4 — magenta */
    };

    int32_t step = (int32_t)graph_state.x_res;   /* every Xres-th dot (p. 3-8) */
    if (step < 1) step = 1;

    bool       plotted[GRAPH_NUM_EQ];
    uint16_t   colors[GRAPH_NUM_EQ];
    GraphPen_t pens[GRAPH_NUM_EQ];
    for (uint8_t eq = 0; eq < GRAPH_NUM_EQ; eq++) {
        plotted[eq] = graph_state.equations[eq][0] != '\0' && graph_state.enabled[eq] && ensure_eq_postfix(eq);
        colors[eq]  = lv_color_to_u16(lv_color_hex(eq_palette[eq]));
        pens[eq]    = GRAPH_PEN_UP;
    }

    if (graph_state.plot_sequential) {   /* one function after the other */
        for (uint8_t eq = 0; eq < GRAPH_NUM_EQ; eq++)
            if (plotted[eq])
                Graph_PlotFunction(graph_buf, &eq_cache[eq].parsed, 0, GRAPH_W - 1, step, colors[eq]);
    } else {   /* Simul: all of them, a column at a time */
        for (int32_t px = 0; px < GRAPH_W; px += step)
            for (uint8_t eq = 0; eq < GRAPH_NUM_EQ; eq++)
                if (plotted[eq]) Graph_PlotColumn(graph_buf, &eq_cache[eq].parsed, px, &pens[eq], colors[eq]);
    }
}

void Graph_SetVisible(bool visible)
{
    if (graph_screen == NULL) return;
    graph_state.active = visible;
    if (visible) {
        lv_obj_clear_flag(graph_screen, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(graph_screen, LV_OBJ_FLAG_HIDDEN);
    }
}

void Graph_InvalidateCache(void)
{
    for (int i = 0; i < GRAPH_NUM_EQ; i++)
        eq_cache[i].valid = false;
    for (int i = 0; i < GRAPH_NUM_PARAM; i++)
        param_cache_x[i].valid = param_cache_y[i].valid = false;
}

/* Plot the selected parametric pairs on the canvas. */
static void plot_parametric(void)
{
    static const uint32_t pair_palette[GRAPH_NUM_PARAM] = {
        COLOR_CURVE_Y1,   /* Pair 1 — white  */
        COLOR_CURVE_Y2,   /* Pair 2 — cyan   */
        COLOR_CURVE_Y3,   /* Pair 3 — yellow */
    };

    double t_step = graph_state.t_step;
    if (t_step <= 0.0) t_step = 0.1309;
    /* T = Tmin + i·Tstep up to Tmax (p. 4-4): counted, not added up, so
     * rounding neither drifts nor adds a point past Tmax. */
    int32_t n_steps = 0;
    double  span    = (graph_state.t_max - graph_state.t_min) / t_step;
    if (span >= 0.0) n_steps = span > 100000.0 ? 100000 : (int32_t)floor(span + 1e-9);

    bool       plotted[GRAPH_NUM_PARAM];
    uint16_t   colors[GRAPH_NUM_PARAM];
    GraphPen_t pens[GRAPH_NUM_PARAM];
    for (uint8_t p = 0; p < GRAPH_NUM_PARAM; p++) {
        plotted[p] = graph_state.param_x[p][0] != '\0' && graph_state.param_y[p][0] != '\0' &&
                     graph_state.param_enabled[p] && ensure_param_postfix(p);
        colors[p]  = lv_color_to_u16(lv_color_hex(pair_palette[p]));
        pens[p]    = GRAPH_PEN_UP;
    }

    if (graph_state.plot_sequential) {   /* one pair after the other */
        for (uint8_t p = 0; p < GRAPH_NUM_PARAM; p++)
            for (int32_t i = 0; plotted[p] && i <= n_steps; i++)
                plot_param_sample(p, graph_state.t_min + i * t_step, colors[p], &pens[p]);
    } else {   /* Simul: all of them, a T step at a time */
        for (int32_t i = 0; i <= n_steps; i++)
            for (uint8_t p = 0; p < GRAPH_NUM_PARAM; p++)
                if (plotted[p]) plot_param_sample(p, graph_state.t_min + i * t_step, colors[p], &pens[p]);
    }
}

/* A cursor centred on the point's dot; none when the dot is off the screen
 * (TRACE above or below the window, p. 3-10). */
static void draw_cursor(int32_t px, int32_t py, int32_t arm, uint32_t rgb)
{
    if (px >= 0 && px < GRAPH_W && py >= 0 && py < GRAPH_H)
        GraphRaster_Cross(graph_buf, px, py, arm, lv_color_to_u16(lv_color_hex(rgb)));
    lv_obj_invalidate(graph_canvas);
}

/* One readout: "<name>=<value>", or "<name>=" when the value is blank. */
static void readout_value(lv_obj_t *lbl, const char *name, double v, bool defined)
{
    char num[24] = "", text[32];
    if (defined) {
        format_graph_coord(v, num, sizeof num);
        Calc_ShowNegSigns(num, sizeof num);   /* as the TI-81 shows them */
    }
    snprintf(text, sizeof text, "%s=%s", name, num);
    readout_set(lbl, text);
}

/* The coordinate readouts for the point (x, y), p. 3-9, 3-10, 4-5: X= and
 * Y=, or R= and θ= in Polar (θ in the angle mode). A value not defined is
 * blank. With @p store, the cursor's variables follow it: X and Y, and R
 * and θ in Polar. */
static void readouts_show(double x, bool x_ok, double y, bool y_ok, bool store)
{
    CalcContext_t *ctx = CalcState_Get();
    if (store && x_ok) ctx->vars['X' - 'A'] = x;
    if (store && y_ok) ctx->vars['Y' - 'A'] = y;
    if (!graph_state.polar_display) {
        readout_value(graph_lbl_x, "X", x, x_ok);
        readout_value(graph_lbl_y, "Y", y, y_ok);
        return;
    }
    bool   ok    = x_ok && y_ok;
    double r     = ok ? sqrt(x * x + y * y) : 0.0;
    double theta = ok ? atan2(y, x) * (ctx->degrees ? 180.0 / CALC_PI_VALUE : 1.0) : 0.0;
    if (store && ok) {
        ctx->vars['R' - 'A']      = r;
        ctx->vars[CALC_VAR_THETA] = theta;
    }
    readout_value(graph_lbl_x, "R", r, ok);
    readout_value(graph_lbl_y, "\xCE\xB8", theta, ok);   /* θ */
}

#define TRACE_RGB 0x00FF00   /* the TRACE cursor: green */
#define TRACE_ARM 5

/* TRACE on parametric pair @p pair at T = t (p. 4-5): T=, X=, Y= and the
 * cursor at the point; T, X and Y updated. */
static void graph_draw_trace_param(double t, uint8_t pair)
{
    CalcContext_t *ctx   = CalcState_Get();
    ctx->vars['T' - 'A'] = t;
    readout_value(graph_lbl_t, "T", t, true);
    if (!ensure_param_postfix(pair)) {
        readouts_show(0.0, false, 0.0, false, true);
        return;
    }
    CalcResult_t rx   = Calc_Eval(ctx, &param_cache_x[pair].parsed, ctx->vars['X' - 'A'], t);
    CalcResult_t ry   = Calc_Eval(ctx, &param_cache_y[pair].parsed, ctx->vars['X' - 'A'], t);
    bool         x_ok = rx.error == CALC_OK && isfinite(rx.value);
    bool         y_ok = ry.error == CALC_OK && isfinite(ry.value);
    readouts_show(rx.value, x_ok, ry.value, y_ok, true);
    if (x_ok && y_ok)
        draw_cursor(graph_coord_math_x_to_px(&graph_state, rx.value),
                    graph_coord_math_y_to_px(&graph_state, ry.value), TRACE_ARM, TRACE_RGB);
}

/* TRACE on Y= function @p eq_idx at x (p. 3-10): X=, Y= (blank where the
 * function is undefined) and the cursor at the point; X and Y updated. */
static void graph_draw_trace_func(double x, uint8_t eq_idx)
{
    readout_set(graph_lbl_t, "");
    CalcResult_t r    = Calc_EvaluateAt(CalcState_Get(), graph_state.equations[eq_idx], x);
    bool         y_ok = graph_state.equations[eq_idx][0] != '\0' && r.error == CALC_OK && isfinite(r.value);
    readouts_show(x, true, r.value, y_ok, true);
    if (y_ok)
        draw_cursor(graph_coord_math_x_to_px(&graph_state, x),
                    graph_coord_math_y_to_px(&graph_state, r.value), TRACE_ARM, TRACE_RGB);
}

void Graph_DrawTrace(double x, uint8_t eq_idx)
{
    if (graph_canvas == NULL) return;

    Graph_Render();   /* the graph without the old cursor; replots only if needed */

    /* Parametric trace: x = t value, eq_idx = pair index (0-2) */
    if (graph_state.param_mode)
        graph_draw_trace_param(x, eq_idx < GRAPH_NUM_PARAM ? eq_idx : 0);
    else
        graph_draw_trace_func(x, eq_idx < GRAPH_NUM_EQ ? eq_idx : 0);
}

void Graph_ClearTrace(void)
{
    if (graph_lbl_x != NULL) readout_set(graph_lbl_x, "");
    if (graph_lbl_y != NULL) readout_set(graph_lbl_y, "");
    if (graph_lbl_t != NULL) readout_set(graph_lbl_t, "");
}

const char *Graph_ReadoutText(GraphReadout_t which)
{
    lv_obj_t *lbl = which == GRAPH_READOUT_X ? graph_lbl_x : which == GRAPH_READOUT_Y ? graph_lbl_y
                                                                                      : graph_lbl_t;
    if (lbl == NULL || lv_obj_has_flag(lbl, LV_OBJ_FLAG_HIDDEN)) return "";
    return lv_label_get_text(lbl);
}

void Graph_DrawFreeCursor(double x, double y)
{
    if (graph_canvas == NULL) return;
    Graph_Render();
    readout_set(graph_lbl_t, "");
    readouts_show(x, true, y, true, true);
    draw_cursor(graph_coord_math_x_to_px(&graph_state, x), graph_coord_math_y_to_px(&graph_state, y),
                5, COLOR_WHITE);
}

void Graph_EraseFreeCursor(void)
{
    if (graph_canvas == NULL || !s_image_valid) return;
    memcpy(graph_buf, graph_image, FRAME_BYTES);
    lv_obj_invalidate(graph_canvas);
}

void Graph_DrawZBox(int32_t px, int32_t py,
                    int32_t px1, int32_t py1,
                    bool corner1_set)
{
    if (graph_canvas == NULL) return;
    Graph_Render();   /* the graph without the old box and cursor */
    if (corner1_set)
        GraphRaster_Box(graph_buf, px1, py1, px, py, lv_color_to_u16(lv_color_hex(COLOR_WHITE)));
    draw_cursor(px, py, 4, COLOR_YELLOW);
    /* the zoom cursors show where they are, without moving X and Y */
    readouts_show(graph_coord_px_to_math_x(&graph_state, px), true,
                  graph_coord_px_to_math_y(&graph_state, py), true, false);
}

void Graph_DrawLineCursor(int32_t px, int32_t py,
                          bool has_preview, int32_t px1, int32_t py1)
{
    if (graph_canvas == NULL) return;

    Graph_Render();

    if (has_preview)
        GraphRaster_Line(graph_buf, px1, py1, px, py, lv_color_to_u16(lv_color_hex(COLOR_WHITE)));
    GraphRaster_Cross(graph_buf, px, py, 4, lv_color_to_u16(lv_color_hex(COLOR_YELLOW)));
    lv_obj_invalidate(graph_canvas);
}

/*---------------------------------------------------------------------------
 * STAT plot helpers (Graph_DrawScatter / XYLine / Histogram)
 *
 * Statistical data is plotted on the graph of the selected functions, and
 * stays there as a drawing until ClrDraw (guidebook p. 7-14): each plot
 * brings the graph image up to date, draws into it, then shows it.
 *---------------------------------------------------------------------------*/

/** Show the graph image, the plot just drawn included. */
static void stat_plot_show(void)
{
    Graph_SetVisible(true);
    Graph_Render();
}

/* Scatter and xyLine: each point a 3×3 + mark, joined in order for xyLine. */
static void stat_points(const StatData_t *d, bool join)
{
    if (graph_image_update()) {
        uint16_t   c   = lv_color_to_u16(lv_color_hex(COLOR_CURVE_Y1));
        GraphPen_t pen = GRAPH_PEN_UP;
        for (uint8_t i = 0; i < d->list_len; i++) {
            int32_t px = graph_coord_math_x_to_px(&graph_state, d->list_x[i]);
            int32_t py = graph_coord_math_y_to_px(&graph_state, d->list_y[i]);
            GraphRaster_Cross(graph_image, px, py, 1, c);
            if (join) GraphPen_To(graph_image, &pen, true, px, py, true, c);
        }
    }
    stat_plot_show();
}

void Graph_DrawScatter(const StatData_t *d) { stat_points(d, false); }

void Graph_DrawXYLine(const StatData_t *d) { stat_points(d, true); }

#define HIST_MAX_BARS 36   /* (Xmax-Xmin)/Xscl, ERROR 16 beyond (p. B-6) */

CalcError_t Graph_DrawHistogram(const StatData_t *d)
{
    /* Bars Xscl wide on multiples of Xscl; a value on an edge counts in the
     * bar to its right; each X counts its Y times, Y being the frequency in
     * one-variable data (p. 7-3, 7-15). */
    double w = graph_state.x_scl;
    if (!(w > 0.0) || (graph_state.x_max - graph_state.x_min) / w > HIST_MAX_BARS) return CALC_ERR_INVALID;
    if (!graph_image_update()) {
        stat_plot_show();
        return CALC_OK;
    }
    double  left                    = floor(graph_state.x_min / w) * w;
    int32_t n                       = (int32_t)ceil((graph_state.x_max - left) / w);   /* <= HIST_MAX_BARS + 1 */
    double  freq[HIST_MAX_BARS + 2] = {0};
    if (n < 1) n = 1;
    if (n > HIST_MAX_BARS + 2) n = HIST_MAX_BARS + 2;
    for (uint8_t i = 0; i < d->list_len; i++) {
        double  pos = floor((d->list_x[i] - left) / w);
        int32_t bar = pos < 0.0 ? 0 : pos >= n ? n - 1
                                               : (int32_t)pos;
        freq[bar] += d->list_y[i];
    }

    /* The tallest bar reaches Ymax: the book does not give the height. */
    double most = 0.0;
    for (int32_t b = 0; b < n; b++)
        most = freq[b] > most ? freq[b] : most;
    uint16_t c    = lv_color_to_u16(lv_color_hex(COLOR_CURVE_Y1));
    int32_t  base = graph_coord_math_y_to_px(&graph_state, graph_state.y_min);
    for (int32_t b = 0; b < n && most > 0.0; b++) {
        if (!(freq[b] > 0.0)) continue;
        double x0  = left + (double)b * w;
        double top = graph_state.y_min + freq[b] / most * (graph_state.y_max - graph_state.y_min);
        GraphRaster_Fill(graph_image, graph_coord_math_x_to_px(&graph_state, x0),
                         graph_coord_math_y_to_px(&graph_state, top),
                         graph_coord_math_x_to_px(&graph_state, x0 + w) - 1, base, c);
    }
    stat_plot_show();
    return CALC_OK;
}


bool Graph_IsVisible(void)
{
    return graph_state.active;
}

int32_t Graph_MathXToPx(double x)
{
    int32_t px = graph_coord_math_x_to_px(&graph_state, x);
    if (px < 0) px = 0;
    if (px >= GRAPH_W) px = GRAPH_W - 1;
    return px;
}

int32_t Graph_MathYToPx(double y)
{
    int32_t py = graph_coord_math_y_to_px(&graph_state, y);
    if (py < 0) py = 0;
    if (py >= GRAPH_H) py = GRAPH_H - 1;
    return py;
}

/*---------------------------------------------------------------------------
 * Unified graph-mode key dispatcher
 *--------------------------------------------------------------------------*/

bool Graph_HandleKey(Token_t t)
{
    switch (Calc_GetMode()) {
    case MODE_GRAPH_YEQ: return Yeq_HandleKey(t);
    case MODE_GRAPH_RANGE: return Range_HandleKey(t);
    case MODE_GRAPH_ZOOM: return Zoom_HandleKey(t);
    case MODE_GRAPH_ZOOM_FACTORS: return ZoomFactors_HandleKey(t);
    case MODE_GRAPH_ZBOX: return ZBox_HandleKey(t);
    case MODE_GRAPH_ZOOM_CURSOR: return ZoomCursor_HandleKey(t);
    case MODE_GRAPH_DRAW_CURSOR: return DrawCursor_HandleKey(t);
    case MODE_GRAPH_TRACE: return Trace_HandleKey(t);
    case MODE_GRAPH_FREE_CURSOR: return FreeCursor_HandleKey(t);
    case MODE_GRAPH_PARAM_YEQ: return ParamYeq_HandleKey(t);
    default: return false;
    }
}
