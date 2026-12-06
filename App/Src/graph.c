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

/* Per-equation postfix cache — avoids re-parsing on every pixel column */
static ParsedExpr_t eq_postfix[GRAPH_NUM_EQ];
static char         eq_postfix_str[GRAPH_NUM_EQ][64];
static bool         eq_postfix_valid[GRAPH_NUM_EQ];

/* Per-pair parametric postfix caches */
static ParsedExpr_t param_postfix_x[GRAPH_NUM_PARAM];
static ParsedExpr_t param_postfix_y[GRAPH_NUM_PARAM];
static char         param_postfix_x_str[GRAPH_NUM_PARAM][64];
static char         param_postfix_y_str[GRAPH_NUM_PARAM][64];
static bool         param_postfix_valid[GRAPH_NUM_PARAM];

/*---------------------------------------------------------------------------
 * Private helpers
 *--------------------------------------------------------------------------*/


/* The multiples of @p scl from lo to hi: first = ceil(lo/scl), last =
 * floor(hi/scl), counted, not added up, so no rounding drifts in. A hair
 * of slack keeps an edge that is a multiple (Xmax = 10, Xscl = 1). */
#define SCALE_SLACK 1e-9
static double scale_first(double lo, double scl) { return ceil(lo / scl - SCALE_SLACK); }
static bool   scale_in(double k, double hi, double scl) { return k * scl <= hi + SCALE_SLACK * scl; }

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
    if (!(g->x_scl > 0.0) || !(g->y_scl > 0.0)) return;
    for (double j = scale_first(g->y_min, g->y_scl); scale_in(j, g->y_max, g->y_scl); j++)
        for (double i = scale_first(g->x_min, g->x_scl); scale_in(i, g->x_max, g->x_scl); i++)
            GraphRaster_Pixel(graph_buf, graph_coord_math_x_to_px(g, i * g->x_scl),
                              graph_coord_math_y_to_px(g, j * g->y_scl), grid_px);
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

    if (g->x_scl > 0.0 && g->y_min <= 0.0 && g->y_max >= 0.0) {
        int32_t py = graph_coord_math_y_to_px(g, 0.0);
        for (double i = scale_first(g->x_min, g->x_scl); scale_in(i, g->x_max, g->x_scl); i++) {
            int32_t px = graph_coord_math_x_to_px(g, i * g->x_scl);
            GraphRaster_Line(graph_buf, px, py - TICK_LEN, px, py + TICK_LEN, tick_px);
        }
    }
    if (g->y_scl > 0.0 && g->x_min <= 0.0 && g->x_max >= 0.0) {
        int32_t px = graph_coord_math_x_to_px(g, 0.0);
        for (double j = scale_first(g->y_min, g->y_scl); scale_in(j, g->y_max, g->y_scl); j++) {
            int32_t py = graph_coord_math_y_to_px(g, j * g->y_scl);
            GraphRaster_Line(graph_buf, px - TICK_LEN, py, px + TICK_LEN, py, tick_px);
        }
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
 *        Shared setup called at the start of plot_functions() and
 *        plot_parametric().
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

/* Validate or rebuild the postfix cache for a Y= equation. */
static bool ensure_eq_postfix(uint8_t eq)
{
    const char *eqstr = graph_state.equations[eq];
    if (eq_postfix_valid[eq] &&
        strncmp(eqstr, eq_postfix_str[eq], sizeof(eq_postfix_str[eq])) == 0)
        return true;
    if (Calc_Parse(CalcState_Get(), eqstr, false, &eq_postfix[eq]) == CALC_OK) {
        strncpy(eq_postfix_str[eq], eqstr, sizeof(eq_postfix_str[eq]) - 1);
        eq_postfix_str[eq][sizeof(eq_postfix_str[eq]) - 1] = '\0';
        eq_postfix_valid[eq]                               = true;
        return true;
    }
    eq_postfix_valid[eq] = false;
    return false;
}

/* Validate or rebuild the postfix cache for a parametric X/Y pair. */
static bool ensure_param_postfix(uint8_t p)
{
    const char *xstr = graph_state.param_x[p];
    const char *ystr = graph_state.param_y[p];
    if (!param_postfix_valid[p] ||
        strncmp(xstr, param_postfix_x_str[p], sizeof(param_postfix_x_str[p])) != 0) {
        if (Calc_Parse(CalcState_Get(), xstr, true, &param_postfix_x[p]) == CALC_OK) {
            strncpy(param_postfix_x_str[p], xstr, sizeof(param_postfix_x_str[p]) - 1);
            param_postfix_x_str[p][sizeof(param_postfix_x_str[p]) - 1] = '\0';
        } else {
            param_postfix_valid[p] = false;
            return false;
        }
    }
    if (!param_postfix_valid[p] ||
        strncmp(ystr, param_postfix_y_str[p], sizeof(param_postfix_y_str[p])) != 0) {
        if (Calc_Parse(CalcState_Get(), ystr, true, &param_postfix_y[p]) == CALC_OK) {
            strncpy(param_postfix_y_str[p], ystr, sizeof(param_postfix_y_str[p]) - 1);
            param_postfix_y_str[p][sizeof(param_postfix_y_str[p]) - 1] = '\0';
            param_postfix_valid[p]                                     = true;
        } else {
            param_postfix_valid[p] = false;
            return false;
        }
    }
    return true;
}

/* Evaluate parametric pair p at T = t and plot it with @p pen. */
static void plot_param_sample(uint8_t p, double t, uint16_t color, GraphPen_t *pen)
{
    CalcContext_t *ctx = CalcState_Get();
    CalcResult_t   rx  = Calc_Eval(ctx, &param_postfix_x[p], ctx->vars['X' - 'A'], t);
    CalcResult_t   ry  = Calc_Eval(ctx, &param_postfix_y[p], ctx->vars['X' - 'A'], t);
    bool defined = rx.error == CALC_OK && ry.error == CALC_OK && isfinite(rx.value) && isfinite(ry.value);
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
 * when there is nothing to show (no canvas yet, or an impossible RANGE). */
static bool graph_image_update(void)
{
    if (graph_canvas == NULL) return false;
    /* Guidebook p. 5-3: Xmin < Xmax and Ymin < Ymax must hold or ERROR 11 RANGE. */
    if (graph_state.x_min >= graph_state.x_max || graph_state.y_min >= graph_state.y_max)
        return false;
    plot_inputs_capture(&s_now);
    if (s_image_valid && plot_inputs_equal(&s_now, &s_plotted)) return true;

    Graph_InvalidateCache();   /* parsing reads the variables' values */
    if (graph_state.param_mode) plot_parametric();
    else plot_functions();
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

void Graph_ClearDrawings(void) { s_image_valid = false; }

/* Plot the selected Y= functions on the canvas. */
static void plot_functions(void)
{
    graph_render_setup();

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
                Graph_PlotFunction(graph_buf, &eq_postfix[eq], 0, GRAPH_W - 1, step, colors[eq]);
    } else {   /* Simul: all of them, a column at a time */
        for (int32_t px = 0; px < GRAPH_W; px += step)
            for (uint8_t eq = 0; eq < GRAPH_NUM_EQ; eq++)
                if (plotted[eq]) Graph_PlotColumn(graph_buf, &eq_postfix[eq], px, &pens[eq], colors[eq]);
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
        eq_postfix_valid[i] = false;
    for (int i = 0; i < GRAPH_NUM_PARAM; i++)
        param_postfix_valid[i] = false;
}

/* Plot the selected parametric pairs on the canvas. */
static void plot_parametric(void)
{
    graph_render_setup();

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

static void draw_crosshair_px(int32_t px, int32_t py, lv_color_t c)
{
    GraphRaster_Cross(graph_buf, px, py, 5, lv_color_to_u16(c));
    lv_obj_invalidate(graph_canvas);
}

/* Parametric trace helper — draws T=/X=/Y= readouts and crosshair for one
 * T value on the given pair index.  Called only from Graph_DrawTrace(). */
static void graph_draw_trace_param(double t, uint8_t pair)
{
    bool angle_degrees = CalcState_Get()->degrees;
    char t_buf[16], xv_buf[16], yv_buf[16], label_buf[20];
    format_graph_coord(t, t_buf, sizeof(t_buf));
    snprintf(label_buf, sizeof(label_buf), "T=%s", t_buf);
    readout_set(graph_lbl_t, label_buf);

    const char *xstr = graph_state.param_x[pair];
    const char *ystr = graph_state.param_y[pair];

    if (strlen(xstr) == 0 || strlen(ystr) == 0 || !param_postfix_valid[pair]) {
        readout_set(graph_lbl_x, "");
        readout_set(graph_lbl_y, "");
        return;
    }

    CalcResult_t rx = Calc_Eval(CalcState_Get(), &param_postfix_x[pair], CalcState_Get()->vars['X' - 'A'], t);
    CalcResult_t ry = Calc_Eval(CalcState_Get(), &param_postfix_y[pair], CalcState_Get()->vars['X' - 'A'], t);

    if (rx.error != CALC_OK || isnan(rx.value) || isinf(rx.value)) {
        readout_set(graph_lbl_x, "X=undef");
        readout_set(graph_lbl_y, "");
        return;
    }
    if (ry.error != CALC_OK || isnan(ry.value) || isinf(ry.value)) {
        format_graph_coord(rx.value, xv_buf, sizeof(xv_buf));
        snprintf(label_buf, sizeof(label_buf), "X=%s", xv_buf);
        readout_set(graph_lbl_x, label_buf);
        readout_set(graph_lbl_y, "Y=undef");
        return;
    }

    if (graph_state.polar_display) {
        double R     = sqrt(rx.value * rx.value + ry.value * ry.value);
        double theta = atan2(ry.value, rx.value);
        if (angle_degrees) theta *= (180.0 / CALC_PI_VALUE);
        CalcState_Get()->vars['R' - 'A'] = R;
        CalcState_Get()->vars[26]        = theta;
        char r_buf[16], th_buf[16];
        format_graph_coord(R, r_buf, sizeof(r_buf));
        format_graph_coord(theta, th_buf, sizeof(th_buf));
        snprintf(label_buf, sizeof(label_buf), "R=%s", r_buf);
        readout_set(graph_lbl_x, label_buf);
        snprintf(label_buf, sizeof(label_buf), "\xCE\xB8=%s", th_buf);
        readout_set(graph_lbl_y, label_buf);
    } else {
        format_graph_coord(rx.value, xv_buf, sizeof(xv_buf));
        snprintf(label_buf, sizeof(label_buf), "X=%s", xv_buf);
        readout_set(graph_lbl_x, label_buf);
        format_graph_coord(ry.value, yv_buf, sizeof(yv_buf));
        snprintf(label_buf, sizeof(label_buf), "Y=%s", yv_buf);
        readout_set(graph_lbl_y, label_buf);
    }

    int32_t px = graph_coord_math_x_to_px(&graph_state, rx.value);
    int32_t py = graph_coord_math_y_to_px(&graph_state, ry.value);

    draw_crosshair_px(px, py, lv_color_hex(0x00FF00));
}

/* Function-mode trace helper — draws X=/Y= readouts and crosshair at x on
 * the given equation index.  Called only from Graph_DrawTrace(). */
static void graph_draw_trace_func(double x, uint8_t eq_idx)
{
    bool        angle_degrees = CalcState_Get()->degrees;
    const char *eqstr         = graph_state.equations[eq_idx];
    char        x_buf[16], y_buf[16], label_buf[20];

    format_graph_coord(x, x_buf, sizeof(x_buf));
    snprintf(label_buf, sizeof(label_buf), "X=%s", x_buf);
    readout_set(graph_lbl_x, label_buf);
    readout_set(graph_lbl_t, "");

    if (strlen(eqstr) == 0) {
        readout_set(graph_lbl_y, "");
        return;
    }

    CalcResult_t r = Calc_EvaluateAt(CalcState_Get(), eqstr, x);

    if (r.error != CALC_OK || isnan(r.value) || isinf(r.value)) {
        readout_set(graph_lbl_y, "Y=undef");
        return;
    }

    if (graph_state.polar_display) {
        double R     = sqrt(x * x + r.value * r.value);
        double theta = atan2(r.value, x);
        if (angle_degrees) theta *= (180.0 / CALC_PI_VALUE);
        CalcState_Get()->vars['R' - 'A'] = R;
        CalcState_Get()->vars[26]        = theta;
        char r_buf[16], th_buf[16];
        format_graph_coord(R, r_buf, sizeof(r_buf));
        format_graph_coord(theta, th_buf, sizeof(th_buf));
        snprintf(label_buf, sizeof(label_buf), "R=%s", r_buf);
        readout_set(graph_lbl_x, label_buf);
        snprintf(label_buf, sizeof(label_buf), "\xCE\xB8=%s", th_buf);
        readout_set(graph_lbl_y, label_buf);
    } else {
        format_graph_coord(r.value, y_buf, sizeof(y_buf));
        snprintf(label_buf, sizeof(label_buf), "Y=%s", y_buf);
        readout_set(graph_lbl_y, label_buf);
    }

    int32_t px = graph_coord_math_x_to_px(&graph_state, x);
    int32_t py = graph_coord_math_y_to_px(&graph_state, r.value);
    draw_crosshair_px(px, py, lv_color_hex(0x00FF00));
}

void Graph_DrawTrace(double x, uint8_t eq_idx)
{
    if (graph_canvas == NULL) return;

    Graph_Render();   /* the graph without the old cursor; replots only if needed */

    /* Parametric trace: x = t value, eq_idx = pair index (0-2) */
    if (graph_state.param_mode)
        graph_draw_trace_param(x, eq_idx < GRAPH_NUM_PARAM ? eq_idx : 0);
    else
        graph_draw_trace_func(x, eq_idx);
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

    char coord_buf[16], lbl_buf[20];
    format_graph_coord(x, coord_buf, sizeof(coord_buf));
    snprintf(lbl_buf, sizeof(lbl_buf), "X=%s", coord_buf);
    readout_set(graph_lbl_x, lbl_buf);
    readout_set(graph_lbl_t, "");
    format_graph_coord(y, coord_buf, sizeof(coord_buf));
    snprintf(lbl_buf, sizeof(lbl_buf), "Y=%s", coord_buf);
    readout_set(graph_lbl_y, lbl_buf);

    int32_t px = graph_coord_math_x_to_px(&graph_state, x);
    int32_t py = graph_coord_math_y_to_px(&graph_state, y);
    draw_crosshair_px(px, py, lv_color_hex(COLOR_WHITE));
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
    bool angle_degrees = CalcState_Get()->degrees;

    Graph_Render();   /* the graph without the old box and cursor */

    if (corner1_set)
        GraphRaster_Box(graph_buf, px1, py1, px, py, lv_color_to_u16(lv_color_hex(COLOR_WHITE)));
    GraphRaster_Cross(graph_buf, px, py, 4, lv_color_to_u16(lv_color_hex(COLOR_YELLOW)));
    lv_obj_invalidate(graph_canvas);

    /* Update coordinate readout — Rect (X/Y) or Polar (R/θ) per MODE row 8 */
    double mx = graph_coord_px_to_math_x(&graph_state, px);
    double my = graph_coord_px_to_math_y(&graph_state, py);
    char   x_buf[16], y_buf[16], label_buf[22];

    if (graph_state.polar_display) {
        double r     = sqrt(mx * mx + my * my);
        double theta = atan2(my, mx);
        if (angle_degrees) theta *= (180.0 / CALC_PI_VALUE);
        CalcState_Get()->vars['X' - 'A'] = mx;
        CalcState_Get()->vars['Y' - 'A'] = my;
        CalcState_Get()->vars['R' - 'A'] = r;
        CalcState_Get()->vars[26]        = theta;
        char r_buf[16], th_buf[16];
        format_graph_coord(r, r_buf, sizeof(r_buf));
        format_graph_coord(theta, th_buf, sizeof(th_buf));
        snprintf(label_buf, sizeof(label_buf), "R=%s", r_buf);
        readout_set(graph_lbl_x, label_buf);
        snprintf(label_buf, sizeof(label_buf), "\xCE\xB8=%s", th_buf);  /* θ= */
        readout_set(graph_lbl_y, label_buf);
    } else {
        format_graph_coord(mx, x_buf, sizeof(x_buf));
        format_graph_coord(my, y_buf, sizeof(y_buf));
        snprintf(label_buf, sizeof(label_buf), "X=%s", x_buf);
        readout_set(graph_lbl_x, label_buf);
        snprintf(label_buf, sizeof(label_buf), "Y=%s", y_buf);
        readout_set(graph_lbl_y, label_buf);
    }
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

void Graph_DrawHistogram(const StatData_t *d)
{
    if (!graph_image_update() || d->list_len == 0) {
        stat_plot_show();
        return;
    }

    double range = graph_state.x_max - graph_state.x_min;
    if (fabs(range) < GRAPH_COORD_MIN_RANGE) {
        stat_plot_show();
        return;
    }

    /* Guidebook p. 7-15: bin width is Xscl; first bin left edge aligns to a
     * multiple of Xscl.  Boundary values go into the bar to the right. */
    double bin_width = graph_state.x_scl;
    if (bin_width <= 0.0) {
        stat_plot_show();
        return;
    }

    double first_bin_left = floor(graph_state.x_min / bin_width) * bin_width;

    /* Cap bin count at GRAPH_W (one pixel wide minimum per bin) */
    double bins_needed = ceil((graph_state.x_max - first_bin_left) / bin_width);
    if (!(bins_needed > 0.0)) {
        stat_plot_show();
        return;
    }
    int32_t n_bins = (bins_needed > GRAPH_W) ? GRAPH_W : (int32_t)bins_needed;

    /* Fixed-size stack array sized to the maximum capped bin count (320 × 4 = 1280 bytes) */
#define HIST_MAX_BINS GRAPH_W
    int32_t counts[HIST_MAX_BINS];
    for (int32_t b = 0; b < n_bins; b++)
        counts[b] = 0;

    for (uint8_t i = 0; i < d->list_len; i++) {
        double x = d->list_x[i];
        /* floorf gives left-edge open boundary: value on edge goes right (next bin) */
        double  pos = floor((x - first_bin_left) / bin_width);
        int32_t bin = (pos < 0.0) ? 0 : (pos >= n_bins) ? n_bins - 1
                                                        : (int32_t)pos;
        counts[bin]++;
    }

    /* Find max count for y scaling */
    int32_t max_count = 1;
    for (int32_t b = 0; b < n_bins; b++)
        if (counts[b] > max_count) max_count = counts[b];

    uint16_t c           = lv_color_to_u16(lv_color_hex(COLOR_CURVE_Y1));
    int32_t  baseline_py = graph_coord_math_y_to_px(&graph_state, graph_state.y_min);
    if (baseline_py < 0) baseline_py = 0;
    if (baseline_py >= GRAPH_H) baseline_py = GRAPH_H - 1;

    for (int32_t b = 0; b < n_bins; b++) {
        if (counts[b] == 0) continue;

        /* Pixel columns for this bin based on math-world bin edges */
        double  bin_math_left  = first_bin_left + (double)b * bin_width;
        double  bin_math_right = bin_math_left + bin_width;
        int32_t x_start        = graph_coord_math_x_to_px(&graph_state, bin_math_left);
        int32_t x_end          = graph_coord_math_x_to_px(&graph_state, bin_math_right) - 1;
        if (x_start < 0) x_start = 0;
        if (x_end >= GRAPH_W) x_end = GRAPH_W - 1;
        if (x_start > x_end) continue;

        double  bar_top_y  = graph_state.y_min +
                             (double)counts[b] / (double)max_count * (graph_state.y_max - graph_state.y_min);
        int32_t bar_top_py = graph_coord_math_y_to_px(&graph_state, bar_top_y);
        if (bar_top_py < 0) bar_top_py = 0;
        if (bar_top_py > GRAPH_H - 1) bar_top_py = GRAPH_H - 1;

        GraphRaster_Fill(graph_image, x_start, bar_top_py, x_end, baseline_py, c);
    }
#undef HIST_MAX_BINS
    stat_plot_show();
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
