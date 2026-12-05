/**
 * @file    graph.c
 * @brief   Graphing subsystem — renders Y= equations using LVGL canvas.
 */
#include "graph.h"
/* Note: app_common.h is included transitively via graph.h */
#include "graph_coord.h"
#include "graph_draw.h"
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
    .t_max           = 6.2832,   /* 2π */
    .t_step          = 0.10472,  /* π/30 */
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


/**
 * @brief Draws the X and Y axes if they fall within the current window.
 */
static void draw_axes(void)
{
    uint16_t axis_px = lv_color_to_u16(lv_color_hex(COLOR_GREY_MED));

    /* Y axis — vertical line at x=0 */
    if (graph_state.x_min <= 0.0 && graph_state.x_max >= 0.0) {
        int32_t px = graph_coord_math_x_to_px(&graph_state, 0.0);
        for (int32_t y = 0; y < GRAPH_H; y++)
            graph_buf[y * GRAPH_W + px] = axis_px;
    }

    /* X axis — horizontal line at y=0 */
    if (graph_state.y_min <= 0.0 && graph_state.y_max >= 0.0) {
        int32_t py = graph_coord_math_y_to_px(&graph_state, 0.0);
        for (int32_t x = 0; x < GRAPH_W; x++)
            graph_buf[py * GRAPH_W + x] = axis_px;
    }
}

/**
 * @brief Draws grid dots at every (x_scl, y_scl) intersection (TI-81 style).
 *        Only drawn when graph_state.grid_on is true.
 */
static void draw_grid(void)
{
    uint16_t grid_px = lv_color_to_u16(lv_color_hex(COLOR_GREY_DARK));

    /* Anchor at multiples of x_scl/y_scl (same as draw_ticks) so dots stay
     * aligned with tick marks after zooming. */
    double gx_start = ceil(graph_state.x_min / graph_state.x_scl) * graph_state.x_scl;
    double gy_start = ceil(graph_state.y_min / graph_state.y_scl) * graph_state.y_scl;

    for (double gy = gy_start; gy <= graph_state.y_max + 1e-6; gy += graph_state.y_scl) {
        int32_t py = graph_coord_math_y_to_px(&graph_state, gy);
        if (py < 0 || py >= GRAPH_H) continue;
        for (double gx = gx_start; gx <= graph_state.x_max + 1e-6; gx += graph_state.x_scl) {
            int32_t px = graph_coord_math_x_to_px(&graph_state, gx);
            if (px < 0 || px >= GRAPH_W) continue;
            graph_buf[py * GRAPH_W + px] = grid_px;
        }
    }
}

/**
 * @brief Draws tick marks along the axes at x_scl and y_scl intervals.
 */
static void draw_ticks(void)
{
    uint16_t      tick_px  = lv_color_to_u16(lv_color_hex(COLOR_GREY_TICK));
    const int32_t TICK_LEN = 3;

    /* X axis ticks */
    if (graph_state.x_scl > 0.0 && graph_state.y_min <= 0.0 && graph_state.y_max >= 0.0) {
        int32_t py = graph_coord_math_y_to_px(&graph_state, 0.0);
        for (double x = 0.0; x <= graph_state.x_max; x += graph_state.x_scl) {
            int32_t px = graph_coord_math_x_to_px(&graph_state, x);
            if (px < 0 || px >= GRAPH_W) continue;
            for (int32_t t = -TICK_LEN; t <= TICK_LEN; t++) {
                int32_t ty = py + t;
                if (ty >= 0 && ty < GRAPH_H)
                    graph_buf[ty * GRAPH_W + px] = tick_px;
            }
        }
        for (double x = 0.0; x >= graph_state.x_min; x -= graph_state.x_scl) {
            int32_t px = graph_coord_math_x_to_px(&graph_state, x);
            if (px < 0 || px >= GRAPH_W) continue;
            for (int32_t t = -TICK_LEN; t <= TICK_LEN; t++) {
                int32_t ty = py + t;
                if (ty >= 0 && ty < GRAPH_H)
                    graph_buf[ty * GRAPH_W + px] = tick_px;
            }
        }
    }

    /* Y axis ticks */
    if (graph_state.y_scl > 0.0 && graph_state.x_min <= 0.0 && graph_state.x_max >= 0.0) {
        int32_t px = graph_coord_math_x_to_px(&graph_state, 0.0);
        for (double y = 0.0; y <= graph_state.y_max; y += graph_state.y_scl) {
            int32_t py = graph_coord_math_y_to_px(&graph_state, y);
            if (py < 0 || py >= GRAPH_H) continue;
            for (int32_t t = -TICK_LEN; t <= TICK_LEN; t++) {
                int32_t tx = px + t;
                if (tx >= 0 && tx < GRAPH_W)
                    graph_buf[py * GRAPH_W + tx] = tick_px;
            }
        }
        for (double y = 0.0; y >= graph_state.y_min; y -= graph_state.y_scl) {
            int32_t py = graph_coord_math_y_to_px(&graph_state, y);
            if (py < 0 || py >= GRAPH_H) continue;
            for (int32_t t = -TICK_LEN; t <= TICK_LEN; t++) {
                int32_t tx = px + t;
                if (tx >= 0 && tx < GRAPH_W)
                    graph_buf[py * GRAPH_W + tx] = tick_px;
            }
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

/*
 * Interpolated left-to-right segment fill for function mode.
 * px always > prev_px (x advances monotonically), so span > 0 is guaranteed.
 */
static void draw_connected_func(int32_t prev_px, int32_t prev_py,
                                int32_t px, int32_t py, uint16_t color)
{
    int32_t span        = px - prev_px;
    int32_t last_interp = prev_py;
    for (int32_t cx = prev_px + 1; cx <= px; cx++) {
        int32_t cur_interp = prev_py +
                             (int32_t)((double)(cx - prev_px) / (double)span * (py - prev_py));
        int32_t y_start    = last_interp < cur_interp ? last_interp : cur_interp;
        int32_t y_end      = last_interp < cur_interp ? cur_interp : last_interp;
        if (y_start < 0) y_start = 0;
        if (y_end >= GRAPH_H) y_end = GRAPH_H - 1;
        for (int32_t y = y_start; y <= y_end; y++)
            graph_buf[y * GRAPH_W + cx] = color;
        last_interp = cur_interp;
    }
}

/*
 * Interpolated segment fill for parametric mode.
 * Handles span == 0 (vertical) and both positive and negative span directions.
 */
static void draw_connected_param(int32_t prev_px, int32_t prev_py,
                                 int32_t px, int32_t py, uint16_t color)
{
    int32_t span = px - prev_px;
    if (span == 0) {
        int32_t y_lo = prev_py < py ? prev_py : py;
        int32_t y_hi = prev_py < py ? py : prev_py;
        for (int32_t y = y_lo; y <= y_hi; y++)
            graph_buf[y * GRAPH_W + px] = color;
    } else {
        int32_t dir  = span > 0 ? 1 : -1;
        int32_t last = prev_py;
        for (int32_t cx = prev_px + dir; cx != px + dir; cx += dir) {
            int32_t cur  = prev_py +
                           (int32_t)((double)(cx - prev_px) / (double)span * (double)(py - prev_py));
            int32_t y_lo = last < cur ? last : cur;
            int32_t y_hi = last < cur ? cur : last;
            if (y_lo < 0) y_lo = 0;
            if (y_hi >= GRAPH_H) y_hi = GRAPH_H - 1;
            for (int32_t y = y_lo; y <= y_hi; y++)
                graph_buf[y * GRAPH_W + cx] = color;
            last = cur;
        }
    }
}

/* Evaluate one function sample at pixel column px and plot it. */
static void plot_func_sample(uint8_t eq, int32_t px, double x,
                             bool connected, uint16_t color,
                             int32_t *prev_px, int32_t *prev_py, bool *prev_valid)
{
    CalcResult_t r = Calc_Eval(CalcState_Get(), &eq_postfix[eq], x, 0.0);
    if (r.error != CALC_OK || isnan(r.value) || isinf(r.value)) {
        *prev_valid = false;
        return;
    }
    int32_t py = graph_coord_math_y_to_px(&graph_state, r.value);
    if (py < 0 || py >= GRAPH_H) {
        *prev_valid = false;
        return;
    }
    if (connected && *prev_valid)
        draw_connected_func(*prev_px, *prev_py, px, py, color);
    else
        graph_buf[py * GRAPH_W + px] = color;
    *prev_px    = px;
    *prev_py    = py;
    *prev_valid = true;
}

/* Evaluate one parametric sample at parameter t and plot it. */
static void plot_param_sample(uint8_t p, double t,
                              bool connected, uint16_t color,
                              int32_t *prev_px, int32_t *prev_py, bool *prev_valid)
{
    CalcResult_t rx = Calc_Eval(CalcState_Get(), &param_postfix_x[p], CalcState_Get()->vars['X' - 'A'], t);
    CalcResult_t ry = Calc_Eval(CalcState_Get(), &param_postfix_y[p], CalcState_Get()->vars['X' - 'A'], t);
    if (rx.error != CALC_OK || ry.error != CALC_OK ||
        isnan(rx.value) || isinf(rx.value) ||
        isnan(ry.value) || isinf(ry.value)) {
        *prev_valid = false;
        return;
    }
    int32_t px = graph_coord_math_x_to_px(&graph_state, rx.value);
    int32_t py = graph_coord_math_y_to_px(&graph_state, ry.value);
    if (px < 0 || px >= GRAPH_W || py < 0 || py >= GRAPH_H) {
        *prev_valid = false;
        return;
    }
    bool no_jump = (px - *prev_px < GRAPH_W / 2) && (*prev_px - px < GRAPH_W / 2);
    if (connected && *prev_valid && no_jump)
        draw_connected_param(*prev_px, *prev_py, px, py, color);
    else
        graph_buf[py * GRAPH_W + px] = color;
    *prev_px    = px;
    *prev_py    = py;
    *prev_valid = true;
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

    int32_t step = (int32_t)graph_state.x_res;
    if (step < 1) step = 1;

    if (graph_state.plot_sequential) {
        /* Sequential: complete one curve entirely before starting the next */
        for (uint8_t eq = 0; eq < GRAPH_NUM_EQ; eq++) {
            if (strlen(graph_state.equations[eq]) == 0 || !graph_state.enabled[eq]) continue;
            if (!ensure_eq_postfix(eq)) continue;

            uint16_t color   = lv_color_to_u16(lv_color_hex(eq_palette[eq]));
            int32_t  prev_px = -1, prev_py = -1;
            bool     prev_valid = false;

            for (int32_t px = 0; px < GRAPH_W; px += step) {
                double x = graph_state.x_min +
                           (double)px / (double)(GRAPH_W - 1) *
                               (graph_state.x_max - graph_state.x_min);
                plot_func_sample(eq, px, x, graph_state.plot_connected, color, &prev_px, &prev_py, &prev_valid);
            }
        }
    } else {
        /* Simultaneous: all curves advance one pixel column at a time */
        bool     skip[GRAPH_NUM_EQ];
        uint16_t colors[GRAPH_NUM_EQ];
        int32_t  prev_py[GRAPH_NUM_EQ], prev_px_s[GRAPH_NUM_EQ];
        bool     prev_valid[GRAPH_NUM_EQ];

        for (uint8_t eq = 0; eq < GRAPH_NUM_EQ; eq++) {
            skip[eq]       = true;
            prev_py[eq]    = -1;
            prev_px_s[eq]  = -1;
            prev_valid[eq] = false;
            if (strlen(graph_state.equations[eq]) == 0 || !graph_state.enabled[eq]) continue;
            if (!ensure_eq_postfix(eq)) continue;
            skip[eq]   = false;
            colors[eq] = lv_color_to_u16(lv_color_hex(eq_palette[eq]));
        }

        for (int32_t px = 0; px < GRAPH_W; px += step) {
            double x = graph_state.x_min +
                       (double)px / (double)(GRAPH_W - 1) *
                           (graph_state.x_max - graph_state.x_min);
            for (uint8_t eq = 0; eq < GRAPH_NUM_EQ; eq++) {
                if (skip[eq]) continue;
                plot_func_sample(eq, px, x, graph_state.plot_connected, colors[eq], &prev_px_s[eq], &prev_py[eq], &prev_valid[eq]);
            }
        }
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

    if (graph_state.plot_sequential) {
        /* Sequential: complete one parametric pair before starting the next */
        for (uint8_t p = 0; p < GRAPH_NUM_PARAM; p++) {
            if (strlen(graph_state.param_x[p]) == 0 || strlen(graph_state.param_y[p]) == 0 ||
                !graph_state.param_enabled[p])
                continue;
            if (!ensure_param_postfix(p)) continue;

            uint16_t color   = lv_color_to_u16(lv_color_hex(pair_palette[p]));
            int32_t  prev_px = -1, prev_py = -1;
            bool     prev_valid = false;

            for (double t = graph_state.t_min;
                 t <= graph_state.t_max + t_step * 0.5;
                 t += t_step) {
                plot_param_sample(p, t, graph_state.plot_connected, color, &prev_px, &prev_py, &prev_valid);
            }
        }
    } else {
        /* Simultaneous: all parametric pairs advance one T step at a time */
        bool     skip[GRAPH_NUM_PARAM];
        uint16_t colors[GRAPH_NUM_PARAM];
        int32_t  prev_px_s[GRAPH_NUM_PARAM], prev_py_s[GRAPH_NUM_PARAM];
        bool     prev_valid[GRAPH_NUM_PARAM];

        for (uint8_t p = 0; p < GRAPH_NUM_PARAM; p++) {
            skip[p]       = true;
            prev_px_s[p]  = -1;
            prev_py_s[p]  = -1;
            prev_valid[p] = false;
            if (strlen(graph_state.param_x[p]) == 0 || strlen(graph_state.param_y[p]) == 0 ||
                !graph_state.param_enabled[p]) continue;
            if (!ensure_param_postfix(p)) continue;
            skip[p]   = false;
            colors[p] = lv_color_to_u16(lv_color_hex(pair_palette[p]));
        }

        for (double t = graph_state.t_min;
             t <= graph_state.t_max + t_step * 0.5;
             t += t_step) {
            for (uint8_t p = 0; p < GRAPH_NUM_PARAM; p++) {
                if (skip[p]) continue;
                plot_param_sample(p, t, graph_state.plot_connected, colors[p], &prev_px_s[p], &prev_py_s[p], &prev_valid[p]);
            }
        }
    }
}

static void draw_crosshair_px(int32_t px, int32_t py, lv_color_t c)
{
    uint16_t      pixel = lv_color_to_u16(c);
    const int32_t ARM   = 5;
    for (int32_t dx = -ARM; dx <= ARM; dx++) {
        int32_t cx = px + dx;
        if (cx >= 0 && cx < GRAPH_W && py >= 0 && py < GRAPH_H)
            graph_buf[py * GRAPH_W + cx] = pixel;
    }
    for (int32_t dy = -ARM; dy <= ARM; dy++) {
        int32_t cy = py + dy;
        if (cy >= 0 && cy < GRAPH_H && px >= 0 && px < GRAPH_W)
            graph_buf[cy * GRAPH_W + px] = pixel;
    }
    /* Mark canvas dirty once after all pixel writes */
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
        if (angle_degrees) theta *= (180.0 / 3.14159265358979);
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
        if (angle_degrees) theta *= (180.0 / 3.14159265358979);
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

    /* Precompute RGB565 pixel values — avoids per-pixel LVGL call overhead in the loops */
    uint16_t box_px = lv_color_to_u16(lv_color_hex(COLOR_WHITE));
    uint16_t cur_px = lv_color_to_u16(lv_color_hex(COLOR_YELLOW));

    if (corner1_set) {
        /* Normalise corners so x0 <= x1 and y0 <= y1 */
        int32_t x0  = px1 < px ? px1 : px;
        int32_t x1c = px1 < px ? px : px1;
        int32_t y0  = py1 < py ? py1 : py;
        int32_t y1c = py1 < py ? py : py1;

        /* Top and bottom edges */
        for (int32_t x = x0; x <= x1c; x++) {
            if (x >= 0 && x < GRAPH_W) {
                if (y0 >= 0 && y0 < GRAPH_H)
                    graph_buf[y0 * GRAPH_W + x] = box_px;
                if (y1c >= 0 && y1c < GRAPH_H)
                    graph_buf[y1c * GRAPH_W + x] = box_px;
            }
        }
        /* Left and right edges */
        for (int32_t y = y0; y <= y1c; y++) {
            if (y >= 0 && y < GRAPH_H) {
                if (x0 >= 0 && x0 < GRAPH_W)
                    graph_buf[y * GRAPH_W + x0] = box_px;
                if (x1c >= 0 && x1c < GRAPH_W)
                    graph_buf[y * GRAPH_W + x1c] = box_px;
            }
        }
    }

    /* Draw crosshair at the moving cursor */
    const int32_t ARM = 4;
    for (int32_t dx = -ARM; dx <= ARM; dx++) {
        int32_t cx = px + dx;
        if (cx >= 0 && cx < GRAPH_W && py >= 0 && py < GRAPH_H)
            graph_buf[py * GRAPH_W + cx] = cur_px;
    }
    for (int32_t dy = -ARM; dy <= ARM; dy++) {
        int32_t cy = py + dy;
        if (cy >= 0 && cy < GRAPH_H && px >= 0 && px < GRAPH_W)
            graph_buf[cy * GRAPH_W + px] = cur_px;
    }

    /* Mark canvas dirty once after all pixel writes — replaces per-pixel invalidation */
    lv_obj_invalidate(graph_canvas);

    /* Update coordinate readout — Rect (X/Y) or Polar (R/θ) per MODE row 8 */
    double mx = graph_coord_px_to_math_x(&graph_state, px);
    double my = graph_coord_px_to_math_y(&graph_state, py);
    char   x_buf[16], y_buf[16], label_buf[22];

    if (graph_state.polar_display) {
        double r     = sqrt(mx * mx + my * my);
        double theta = atan2(my, mx);
        if (angle_degrees) theta *= (180.0 / 3.14159265358979);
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

    uint16_t line_px = lv_color_to_u16(lv_color_hex(COLOR_WHITE));
    uint16_t cur_px  = lv_color_to_u16(lv_color_hex(COLOR_YELLOW));

    if (has_preview) {
        int32_t dx = px - px1, dy = py - py1;
        int32_t ax  = dx < 0 ? -dx : dx;
        int32_t ay  = dy < 0 ? -dy : dy;
        int32_t sx  = dx >= 0 ? 1 : -1;
        int32_t sy  = dy >= 0 ? 1 : -1;
        int32_t err = ax - ay;
        int32_t cx = px1, cy = py1;
        while (1) {
            if (cx >= 0 && cx < GRAPH_W && cy >= 0 && cy < GRAPH_H)
                graph_buf[cy * GRAPH_W + cx] = line_px;
            if (cx == px && cy == py) break;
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

    const int32_t ARM = 4;
    for (int32_t d = -ARM; d <= ARM; d++) {
        int32_t cx = px + d;
        if (cx >= 0 && cx < GRAPH_W && py >= 0 && py < GRAPH_H)
            graph_buf[py * GRAPH_W + cx] = cur_px;
    }
    for (int32_t d = -ARM; d <= ARM; d++) {
        int32_t cy = py + d;
        if (cy >= 0 && cy < GRAPH_H && px >= 0 && px < GRAPH_W)
            graph_buf[cy * GRAPH_W + px] = cur_px;
    }

    lv_obj_invalidate(graph_canvas);
}

/*---------------------------------------------------------------------------
 * STAT plot helpers (Graph_DrawScatter / XYLine / Histogram)
 *
 * Statistical data is plotted on the graph of the selected functions, and
 * stays there as a drawing until ClrDraw (guidebook p. 7-14): each plot
 * brings the graph image up to date, draws into it, then shows it.
 *---------------------------------------------------------------------------*/

/** Bresenham line between two canvas pixel coordinates. */
static void draw_line_px(int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                         lv_color_t color)
{
    uint16_t px_val = lv_color_to_u16(color);
    int32_t  dx = x1 - x0, dy = y1 - y0;
    int32_t  ax  = dx < 0 ? -dx : dx;
    int32_t  ay  = dy < 0 ? -dy : dy;
    int32_t  sx  = dx >= 0 ? 1 : -1;
    int32_t  sy  = dy >= 0 ? 1 : -1;
    int32_t  err = ax - ay;
    int32_t  cx = x0, cy = y0;
    while (1) {
        if (cx >= 0 && cx < GRAPH_W && cy >= 0 && cy < GRAPH_H)
            graph_image[cy * GRAPH_W + cx] = px_val;
        if (cx == x1 && cy == y1) break;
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

/** Show the graph image, the plot just drawn included. */
static void stat_plot_show(void)
{
    Graph_SetVisible(true);
    Graph_Render();
}

void Graph_DrawScatter(const StatData_t *d)
{
    if (!graph_image_update() || d->list_len == 0) {
        stat_plot_show();
        return;
    }

    uint16_t c = lv_color_to_u16(lv_color_hex(COLOR_CURVE_Y1));
    for (uint8_t i = 0; i < d->list_len; i++) {
        int32_t px = graph_coord_math_x_to_px(&graph_state, d->list_x[i]);
        int32_t py = graph_coord_math_y_to_px(&graph_state, d->list_y[i]);
        /* 3×3 cross */
        for (int32_t dx = -1; dx <= 1; dx++) {
            int32_t ex = px + dx;
            if (ex >= 0 && ex < GRAPH_W && py >= 0 && py < GRAPH_H)
                graph_image[py * GRAPH_W + ex] = c;
        }
        for (int32_t dy = -1; dy <= 1; dy++) {
            int32_t ey = py + dy;
            if (px >= 0 && px < GRAPH_W && ey >= 0 && ey < GRAPH_H)
                graph_image[ey * GRAPH_W + px] = c;
        }
    }
    stat_plot_show();
}

void Graph_DrawXYLine(const StatData_t *d)
{
    if (!graph_image_update() || d->list_len == 0) {
        stat_plot_show();
        return;
    }

    lv_color_t c   = lv_color_hex(COLOR_CURVE_Y1);
    uint16_t   c16 = lv_color_to_u16(c);
    /* Draw scatter crosses */
    for (uint8_t i = 0; i < d->list_len; i++) {
        int32_t px = graph_coord_math_x_to_px(&graph_state, d->list_x[i]);
        int32_t py = graph_coord_math_y_to_px(&graph_state, d->list_y[i]);
        for (int32_t dx = -1; dx <= 1; dx++) {
            int32_t ex = px + dx;
            if (ex >= 0 && ex < GRAPH_W && py >= 0 && py < GRAPH_H)
                graph_image[py * GRAPH_W + ex] = c16;
        }
        for (int32_t dy = -1; dy <= 1; dy++) {
            int32_t ey = py + dy;
            if (px >= 0 && px < GRAPH_W && ey >= 0 && ey < GRAPH_H)
                graph_image[ey * GRAPH_W + px] = c16;
        }
    }
    /* Connect consecutive points */
    for (uint8_t i = 1; i < d->list_len; i++) {
        int32_t x0 = graph_coord_math_x_to_px(&graph_state, d->list_x[i - 1]);
        int32_t y0 = graph_coord_math_y_to_px(&graph_state, d->list_y[i - 1]);
        int32_t x1 = graph_coord_math_x_to_px(&graph_state, d->list_x[i]);
        int32_t y1 = graph_coord_math_y_to_px(&graph_state, d->list_y[i]);
        draw_line_px(x0, y0, x1, y1, c);
    }
    stat_plot_show();
}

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

        int32_t y_top    = bar_top_py;
        int32_t y_bottom = baseline_py;
        if (y_top > y_bottom) {
            int32_t tmp = y_top;
            y_top       = y_bottom;
            y_bottom    = tmp;
        }

        for (int32_t px = x_start; px <= x_end; px++) {
            for (int32_t py = y_top; py <= y_bottom; py++) {
                graph_image[py * GRAPH_W + px] = c;
            }
        }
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
