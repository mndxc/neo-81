/**
 * @file    test_graph_explore.c
 * @brief   Exploring a graph (guidebook p. 3-9, 3-10, 4-5): TRACE and the
 *          free-moving cursor, pressed on the whole calculator. Where the
 *          cursor is drawn (graph_probe.h, on the screen), what the readouts
 *          show, and which variables they update.
 */

#include "unity.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "graph_probe.h"
#include "ui_test.h"
#include "calc_state.h"

#define PI   3.14159265358979323846
#define SQRT "\xE2\x88\x9A"
#define ARM  5   /* the TRACE and free cursors' arms */

static double              var(char name) { return CalcState_Get()->vars[name - 'A']; }
static double              theta(void) { return CalcState_Get()->vars[CALC_VAR_THETA]; }
static const GraphState_t *gs(void) { return Graph_GetState(); }

static void press_n(const char *key, int n)
{
    for (int i = 0; i < n; i++)
        UiTest_Press(key);
}

/* The plotted column nearest the middle: a multiple of Xres (p. 3-10). */
static int middle_col(int xres) { return (int)floor((GRAPH_W - 1) / 2.0 / xres + 0.5) * xres; }

static double f_cubic(double x) { return x * x * x - 8 * x; }
static double f_sq(double x) { return x * x; }
static double f_sin(double x) { return sin(x); }
static double f_x(double x) { return x; }
static double f_sqrt(double x) { return x < 0 ? (double)NAN : sqrt(x); }

/* The screen: the graph of Y1 = @p f, with the TRACE cursor at X = x on it,
 * unless the point is above or below the window (then no cursor, p. 3-10). */
static void verify_trace_screen(GraphProbeFn f, double x, const char *what)
{
    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f);
    double y = f(x);
    int    r = GraphProbe_Row(y);
    if (isfinite(y) && r >= 0 && r < GRAPH_H)
        GraphProbe_ExpectCursorPx(GraphProbe_Col(x), r, ARM, GRAPH_PROBE_TRACE);
    GraphProbe_VerifyScreen(what);
}

/* The readouts and X, Y show the point (x, f(x)); Y is blank where f is undefined. */
static void assert_trace_point(GraphProbeFn f, double x)
{
    double y = f(x);
    GraphProbe_AssertReadout(GRAPH_READOUT_X, "X", x);
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, x, var('X'), "TRACE updates X");
    if (isfinite(y)) {
        GraphProbe_AssertReadout(GRAPH_READOUT_Y, "Y", y);
        TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9 * (1 + fabs(y)), y, var('Y'), "TRACE updates Y");
    } else {
        TEST_ASSERT_EQUAL_STRING_MESSAGE("Y=", GraphProbe_Readout(GRAPH_READOUT_Y), "undefined: Y is blank");
    }
}

/* ---- TRACE along a function (p. 3-10) ------------------------------------------ */

typedef struct {
    const char  *name;
    const char  *expr;
    GraphProbeFn f;
    double       win[4];   /* all 0: standard */
    int          xres;
} TraceCase;

static const TraceCase k_traces[] = {
    {"Y=X^3-8X", "X^3-8X", f_cubic, {0}, 1},
    {"Y=X^3-8X, Xres 3", "X^3-8X", f_cubic, {0}, 3},
    {"Y=X^3-8X, Xres 8", "X^3-8X", f_cubic, {0}, 8},
    {"Y=sin X, trig window", "sin(X)", f_sin, {-2 * PI, 2 * PI, -3, 3}, 1},
    {"Y=X, off the origin", "X", f_x, {3, 4, 3, 4}, 1},
};
static int s_case;

/* TRACE starts on the first selected function at the middle plotted point;
 * each arrow moves to the next plotted point (every Xres-th dot). */
static void test_trace(void)
{
    const TraceCase *k = &k_traces[s_case];
    GraphProbe_Reset();
    if (k->win[1] != 0) Graph_SetWindow(k->win[0], k->win[1], k->win[2], k->win[3], 1, 1, k->xres);
    else Graph_SetWindow(-10, 10, -10, 10, 1, 1, k->xres);
    GraphProbe_SetY(1, k->expr);   /* Y2: the first selected one */
    UiTest_Press("TRACE");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, Graph_GetTraceState()->eq_idx, "on the first selected function");

    int    c = middle_col(k->xres);
    double x = GraphProbe_X(c);
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, x, Graph_GetTraceState()->x, "at the middle plotted point");

    UiTest_Press("RIGHT RIGHT RIGHT RIGHT RIGHT LEFT LEFT");   /* +3 points */
    x = GraphProbe_X(middle_col(k->xres) + 3 * k->xres);
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, x, Graph_GetTraceState()->x, "three plotted points on");
    assert_trace_point(k->f, x);
}

/* The cursor on the screen, on the curve, with the graph under it. */
static void test_trace_screen(void)
{
    GraphProbe_Reset();
    GraphProbe_SetY(0, "X^3-8X");
    UiTest_Press("TRACE");
    double x = GraphProbe_X(middle_col(1));
    assert_trace_point(f_cubic, x);
    verify_trace_screen(f_cubic, x, "TRACE at the middle");
    press_n("LEFT", 25);
    x = GraphProbe_X(middle_col(1) - 25);
    assert_trace_point(f_cubic, x);
    verify_trace_screen(f_cubic, x, "TRACE 25 points left");
}

/* Above the window the cursor disappears; the coordinates go on (p. 3-10). */
static void test_trace_off_screen(void)
{
    GraphProbe_Reset();
    GraphProbe_SetY(0, "X^2");
    UiTest_Press("TRACE");
    press_n("RIGHT", 60);   /* X = 3.8: Y = 14.4, above Ymax */
    double x = GraphProbe_X(middle_col(1) + 60);
    TEST_ASSERT_TRUE(f_sq(x) > 10);
    assert_trace_point(f_sq, x);
    verify_trace_screen(f_sq, x, "TRACE above the window: no cursor");
}

/* Undefined: Y is blank, no cursor (p. 3-10). */
static void test_trace_undefined(void)
{
    GraphProbe_Reset();
    GraphProbe_SetY(0, SQRT "(X)");
    UiTest_Press("TRACE");
    press_n("LEFT", 5);
    double x = GraphProbe_X(middle_col(1) - 5);
    TEST_ASSERT_TRUE(x < 0);
    assert_trace_point(f_sqrt, x);
    verify_trace_screen(f_sqrt, x, "TRACE where Y is undefined: no cursor");
}

/* Past the edge with Xres 1 the window pans, and the trace goes on (p. 3-10). */
static void test_trace_pan(void)
{
    GraphProbe_Reset();
    GraphProbe_SetY(0, "X^3-8X");
    UiTest_Press("TRACE");
    press_n("RIGHT", GRAPH_W - 1 - middle_col(1));   /* the last column */
    double x = GraphProbe_X(GRAPH_W - 1);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, x, Graph_GetTraceState()->x);
    double w = gs()->x_max - gs()->x_min, dw = GraphProbe_DotWidth();

    UiTest_Press("RIGHT");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, w, gs()->x_max - gs()->x_min, "pans: same width");
    TEST_ASSERT_TRUE_MESSAGE(gs()->x_min > -10 + dw, "pans right");
    double xn = x + dw;
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, xn, Graph_GetTraceState()->x, "the next point");
    double cf = GraphProbe_ColF(xn);
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-6, round(cf), cf, "still on a plotted point");
    assert_trace_point(f_cubic, xn);
    verify_trace_screen(f_cubic, xn, "after panning right");

    Graph_SetTraceX(GraphProbe_X(0));
    double xmin = gs()->x_min;
    UiTest_Press("LEFT");
    TEST_ASSERT_TRUE_MESSAGE(gs()->x_min < xmin, "pans left");
    cf = GraphProbe_ColF(Graph_GetTraceState()->x);
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-6, round(cf), cf, "on a plotted point");
}

/* With Xres above 1 there is no panning: the trace stops at the last point. */
static void test_trace_no_pan_xres(void)
{
    GraphProbe_Reset();
    Graph_SetWindow(-10, 10, -10, 10, 1, 1, 2);
    GraphProbe_SetY(0, "X");
    UiTest_Press("TRACE");
    press_n("RIGHT", 90);
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, -10.0, gs()->x_min, "no pan");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, GraphProbe_X(318), Graph_GetTraceState()->x, "stops at the last plotted point");
}

/* ---- Parametric TRACE (p. 4-5) ---------------------------------------------------- */

static double rose_x(double t) { return 11 * sin(4 * t) * cos(t); }
static double rose_y(double t) { return 11 * sin(4 * t) * sin(t); }

static void assert_param_point(double t)
{
    double x = rose_x(t), y = rose_y(t);
    GraphProbe_AssertReadout(GRAPH_READOUT_T, "T", t);
    GraphProbe_AssertReadout(GRAPH_READOUT_X, "X", x);
    GraphProbe_AssertReadout(GRAPH_READOUT_Y, "Y", y);
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, t, var('T'), "TRACE updates T");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, x, var('X'), "TRACE updates X");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, y, var('Y'), "TRACE updates Y");
}

/* The rose of p. 4-8: TRACE starts at the middle T, moves a Tstep at a
 * time, and stops at Tmax and at Tmin. */
static void test_trace_param(void)
{
    GraphProbe_Reset();
    Graph_SetParamMode(true);
    GraphProbe_SetParam(0, "11sin(4T)cos(T)", "11sin(4T)sin(T)");
    UiTest_Press("TRACE");
    double step = PI / 30;
    assert_param_point(PI);   /* the middle of 0..2π */

    GraphProbe_Begin();
    GraphProbe_ExpectParametric(0, rose_x, rose_y);
    GraphProbe_ExpectCursorPx(GraphProbe_Col(rose_x(PI + 2 * step)), GraphProbe_Row(rose_y(PI + 2 * step)), ARM,
                              GRAPH_PROBE_TRACE);
    UiTest_Press("RIGHT RIGHT");
    assert_param_point(PI + 2 * step);
    GraphProbe_VerifyScreen("parametric TRACE");

    press_n("RIGHT", 40);
    assert_param_point(2 * PI);   /* stops at Tmax */
    press_n("LEFT", 80);
    assert_param_point(0);        /* stops at Tmin */
}

/* Tmax not a multiple of Tstep: the points are Tmin + k·Tstep up to Tmax. */
static void test_trace_param_uneven(void)
{
    GraphProbe_Reset();
    Graph_SetParamMode(true);
    Graph_SetParamWindow(0, 1, 0.3);   /* points 0, .3, .6, .9 */
    GraphProbe_SetParam(0, "T", "T");
    UiTest_Press("TRACE");
    GraphProbe_AssertReadout(GRAPH_READOUT_T, "T", 0.6);
    UiTest_Press("RIGHT RIGHT RIGHT");
    GraphProbe_AssertReadout(GRAPH_READOUT_T, "T", 0.9);
    press_n("LEFT", 5);
    GraphProbe_AssertReadout(GRAPH_READOUT_T, "T", 0.0);
}

/* ---- Polar coordinates (p. 3-9, 3-10) ------------------------------------------------ */

/* In Polar, R and θ are shown and X, Y, R, θ all updated; θ in the angle mode. */
static void test_trace_polar(void)
{
    for (int deg = 0; deg <= 1; deg++) {
        GraphProbe_Reset();
        Graph_SetPolarDisplay(true);
        CalcState_Get()->degrees = deg;
        GraphProbe_SetY(0, CALC_SYM_NEG "X");
        UiTest_Press("TRACE");
        press_n("LEFT", 40);
        double x = GraphProbe_X(middle_col(1) - 40), y = -x;
        double r = hypot(x, y), th = atan2(y, x) * (deg ? 180 / PI : 1);
        GraphProbe_AssertReadout(GRAPH_READOUT_X, "R", r);
        GraphProbe_AssertReadout(GRAPH_READOUT_Y, "\xCE\xB8", th);
        TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, r, var('R'), "R updated");
        TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, th, theta(), "θ updated");
        TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, x, var('X'), "X updated");
        TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, y, var('Y'), "Y updated");
    }
}

/* ---- The free-moving cursor (p. 3-9) --------------------------------------------------- */

/* Moves from dot to dot; shows and stores the coordinates of its dot. */
static void test_free_cursor(void)
{
    GraphProbe_Reset();
    GraphProbe_SetY(0, "X^3-8X");
    UiTest_Press("GRAPH RIGHT RIGHT RIGHT UP UP");
    int    c = GRAPH_W / 2 + 3, r = GRAPH_H / 2 - 2;
    double x = GraphProbe_X(c), y = GraphProbe_Y(r);
    GraphProbe_AssertReadout(GRAPH_READOUT_X, "X", x);
    GraphProbe_AssertReadout(GRAPH_READOUT_Y, "Y", y);
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, x, var('X'), "the cursor updates X");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, y, var('Y'), "the cursor updates Y");

    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_cubic);
    GraphProbe_ExpectCursorPx(c, r, ARM, GRAPH_PROBE_WHITE);
    GraphProbe_VerifyScreen("the free cursor");

    press_n("LEFT", 200);   /* stops at the edges */
    press_n("DOWN", 150);
    GraphProbe_AssertReadout(GRAPH_READOUT_X, "X", -10);
    GraphProbe_AssertReadout(GRAPH_READOUT_Y, "Y", -10);
}

/* In Polar the free cursor shows R and θ, and updates X, Y, R, θ. */
static void test_free_cursor_polar(void)
{
    GraphProbe_Reset();
    Graph_SetPolarDisplay(true);
    UiTest_Press("GRAPH");
    press_n("RIGHT", 30);
    press_n("UP", 40);
    double x = GraphProbe_X(GRAPH_W / 2 + 30), y = GraphProbe_Y(GRAPH_H / 2 - 40);
    GraphProbe_AssertReadout(GRAPH_READOUT_X, "R", hypot(x, y));
    GraphProbe_AssertReadout(GRAPH_READOUT_Y, "\xCE\xB8", atan2(y, x));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, x, var('X'));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, y, var('Y'));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, hypot(x, y), var('R'));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, atan2(y, x), theta());
}

/* ---- Runner ---------------------------------------------------------------------------- */

void setUp(void) {}
void tearDown(void) {}

static char s_names[32][96];
static int  s_nnames;
static void run_case(void (*fn)(void), int i, const char *name)
{
    s_case  = i;
    char *n = s_names[s_nnames++ % 32];
    snprintf(n, sizeof s_names[0], "%s", name);
    UnityDefaultTestRun(fn, n, __LINE__);
}

int main(void)
{
    UNITY_BEGIN();
    char name[96];
    for (int i = 0; i < (int)(sizeof k_traces / sizeof k_traces[0]); i++) {
        snprintf(name, sizeof name, "TRACE %s", k_traces[i].name);
        run_case(test_trace, i, name);
    }
    RUN_TEST(test_trace_screen);
    RUN_TEST(test_trace_off_screen);
    RUN_TEST(test_trace_undefined);
    RUN_TEST(test_trace_pan);
    RUN_TEST(test_trace_no_pan_xres);
    RUN_TEST(test_trace_param);
    RUN_TEST(test_trace_param_uneven);
    RUN_TEST(test_trace_polar);
    RUN_TEST(test_free_cursor);
    RUN_TEST(test_free_cursor_polar);
    return UNITY_END();
}
