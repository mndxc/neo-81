/**
 * @file    test_graph_zoom.c
 * @brief   ZOOM (guidebook p. 3-11 to 3-16), pressed on the whole calculator:
 *          the RANGE each item sets, checked against the book's numbers or
 *          the property it promises, and the graph replotted in the new
 *          window, checked pixel by pixel (graph_probe.h).
 */

#include "unity.h"
#include <math.h>
#include <stdio.h>

#include "graph_probe.h"
#include "graph_ui_range.h"
#include "ui_test.h"

#define PI   3.14159265358979323846
#define SQRT "\xE2\x88\x9A"

static double f_cubic(double x) { return x * x * x - 8 * x; }
static double f_circle_top(double x) { return 100 - x * x < 0 ? (double)NAN : sqrt(100 - x * x); }
static double f_circle_bottom(double x) { return -f_circle_top(x); }

static const GraphState_t *gs(void) { return Graph_GetState(); }

/* Y1 = X^3-8X, in the window (xmin..ymax, scales, Xres). */
static void setup(double xmin, double xmax, double ymin, double ymax, double xscl, double yscl, double xres)
{
    GraphProbe_Reset();
    Graph_SetWindow(xmin, xmax, ymin, ymax, xscl, yscl, xres);
    GraphProbe_SetY(0, "X^3-8X");
}

/* The graph was replotted in the window ZOOM set. */
static void verify_replotted(const char *what)
{
    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_cubic);
    GraphProbe_Verify(what);
}

static void assert_window(const char *what, double xmin, double xmax, double xscl,
                          double ymin, double ymax, double yscl, double xres)
{
    char msg[96];
    snprintf(msg, sizeof msg, "%s: Xmin", what);
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, xmin, gs()->x_min, msg);
    snprintf(msg, sizeof msg, "%s: Xmax", what);
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, xmax, gs()->x_max, msg);
    snprintf(msg, sizeof msg, "%s: Xscl", what);
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, xscl, gs()->x_scl, msg);
    snprintf(msg, sizeof msg, "%s: Ymin", what);
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, ymin, gs()->y_min, msg);
    snprintf(msg, sizeof msg, "%s: Ymax", what);
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, ymax, gs()->y_max, msg);
    snprintf(msg, sizeof msg, "%s: Yscl", what);
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, yscl, gs()->y_scl, msg);
    snprintf(msg, sizeof msg, "%s: Xres", what);
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, xres, gs()->x_res, msg);
}

/* Press @p key @p n times. */
static void press_n(const char *key, int n)
{
    for (int i = 0; i < n; i++)
        UiTest_Press(key);
}

/* ---- Standard and Trig: the book's numbers (p. 3-16, 4-5) ---------------- */

/* Standard: -10..10 both ways, scales 1, and Xres back to 1 ("Xres remains
 * unchanged, except in Standard"). */
static void test_standard(void)
{
    setup(-3, 7, -1, 2, 0.5, 0.2, 3);
    UiTest_Press("ZOOM 6");
    assert_window("Standard", -10, 10, 1, -10, 10, 1, 1);
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    verify_replotted("after ZOOM Standard");
}

/* In Param, Standard also resets T: 0 to 2π by π/30 (p. 4-5). */
static void test_standard_param(void)
{
    setup(-3, 7, -1, 2, 0.5, 0.2, 1);
    Graph_SetParamMode(true);
    Graph_SetParamWindow(-1, 3, 0.5);
    UiTest_Press("ZOOM 6");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, 0.0, gs()->t_min, "Tmin");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, 2 * PI, gs()->t_max, "Tmax = 2π = 6.283185307");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, PI / 30, gs()->t_step, "Tstep = π/30 = .104719755");
}

/* Trig: X from -2π to 2π by π/2, Y from -3 to 3 by .25; Xres kept (p. 3-16). */
static void test_trig(void)
{
    setup(-3, 7, -1, 2, 0.5, 0.2, 2);
    UiTest_Press("ZOOM 7");
    assert_window("Trig", -2 * PI, 2 * PI, PI / 2, -3, 3, 0.25, 2);
    verify_replotted("after ZOOM Trig");
}

/* Trig in Param leaves T alone (p. 4-5: only Standard changes it). */
static void test_trig_param_keeps_t(void)
{
    setup(-3, 7, -1, 2, 0.5, 0.2, 1);
    Graph_SetParamMode(true);
    Graph_SetParamWindow(-1, 3, 0.5);
    UiTest_Press("ZOOM 7");
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, -1.0, gs()->t_min);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 3.0, gs()->t_max);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 0.5, gs()->t_step);
}

/* ---- Square: equal dots, same middle (p. 3-16, 3-20) --------------------- */

static const double k_square_windows[][4] = {
    {-10, 10, -10, 10},   /* the circle of p. 3-20 */
    {-1, 1, -10, 10},     /* tall */
    {-50, 50, -1, 1},     /* wide */
    {3, 4, 100, 180},     /* off the origin */
};
static int s_case;

static void test_square(void)
{
    const double *w = k_square_windows[s_case];
    GraphProbe_Reset();
    Graph_SetWindow(w[0], w[1], w[2], w[3], 0.5, 2, 2);
    GraphProbe_SetY(0, SQRT "(100-X^2)");
    GraphProbe_SetY(1, "-" SQRT "(100-X^2)");
    UiTest_Press("ZOOM 5");

    char what[64];
    snprintf(what, sizeof what, "Square from %g..%g x %g..%g", w[0], w[1], w[2], w[3]);
    double dw = GraphProbe_DotWidth(), dh = GraphProbe_DotHeight();
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-12 * dw, dw, dh, "a dot is as tall as it is wide");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, (w[0] + w[1]) / 2, (gs()->x_min + gs()->x_max) / 2, "same middle X");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, (w[2] + w[3]) / 2, (gs()->y_min + gs()->y_max) / 2, "same middle Y");
    TEST_ASSERT_TRUE_MESSAGE(gs()->x_min <= w[0] + 1e-9 && gs()->x_max >= w[1] - 1e-9 &&
                                 gs()->y_min <= w[2] + 1e-9 && gs()->y_max >= w[3] - 1e-9,
                             "the old window is still all in view");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-12, 0.5, gs()->x_scl, "Xscl unchanged");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-12, 2.0, gs()->y_scl, "Yscl unchanged");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-12, 2.0, gs()->x_res, "Xres unchanged");

    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_circle_top);
    GraphProbe_ExpectFunction(1, f_circle_bottom);
    GraphProbe_Verify(what);
}

/* ---- Integer: every dot's middle an integer (p. 3-16) --------------------- */

static void test_integer(void)
{
    setup(-10, 10, -10, 10, 1, 1, 1);
    UiTest_Press("ZOOM 8");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_ZOOM_CURSOR, UiTest_Mode());
    press_n("RIGHT", 30);   /* to dot (190, 105) */
    press_n("UP", 15);
    double px = GraphProbe_X(190), py = GraphProbe_Y(105);   /* in the old window */
    UiTest_Press("ENTER");

    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, 1.0, GraphProbe_DotWidth(), "a dot is 1 wide");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, 1.0, GraphProbe_DotHeight(), "a dot is 1 tall");
    for (int c = 0; c < GRAPH_W; c += 29) {
        double x = GraphProbe_X(c);
        TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, round(x), x, "every column's X is an integer");
    }
    for (int r = 0; r < GRAPH_H; r += 17) {
        double y = GraphProbe_Y(r);
        TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, round(y), y, "every row's Y is an integer");
    }
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-12, 10.0, gs()->x_scl, "Xscl = 10");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-12, 10.0, gs()->y_scl, "Yscl = 10");
    /* the picked point, to the nearest integer, is the middle dot */
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, round(px), GraphProbe_X(GRAPH_W / 2), "centred on the picked X");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, round(py), GraphProbe_Y(GRAPH_H / 2), "centred on the picked Y");
    verify_replotted("after ZOOM Integer");
}

/* ---- Zoom In, Zoom Out: by the factors, around the cursor (p. 3-13, 3-14) */

typedef struct {
    const char *name;
    const char *item;   /* "2" In, "3" Out */
    double      xf, yf;
} ZoomCase;

static const ZoomCase k_zooms[] = {
    {"Zoom In, factors 4", "2", 4, 4},
    {"Zoom In, factors 2 and 3", "2", 2, 3},
    {"Zoom Out, factors 4", "3", 4, 4},
    {"Zoom Out, factors 1.5 and 1", "3", 1.5, 1},
};

static void test_zoom_in_out(void)
{
    const ZoomCase *k  = &k_zooms[s_case];
    bool            in = k->item[0] == '2';
    setup(-10, 10, -10, 10, 1, 1, 1);
    ZoomFactors_Set(k->xf, k->yf);
    UiTest_Press("ZOOM");
    UiTest_Press(k->item);
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_ZOOM_CURSOR, UiTest_Mode());

    /* the special cursor, in the middle of the graph */
    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_cubic);
    GraphProbe_ExpectCursorPx(GRAPH_W / 2, GRAPH_H / 2, 4, GRAPH_PROBE_YELLOW);
    GraphProbe_VerifyScreen("the zoom cursor");

    press_n("RIGHT", 40);   /* to dot (200, 130) */
    press_n("DOWN", 10);
    double cx = GraphProbe_X(200), cy = GraphProbe_Y(130);
    double w = gs()->x_max - gs()->x_min, h = gs()->y_max - gs()->y_min;
    UiTest_Press("ENTER");

    double xs = in ? 1 / k->xf : k->xf, ys = in ? 1 / k->yf : k->yf;
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, w * xs, gs()->x_max - gs()->x_min, "width by XFact");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, h * ys, gs()->y_max - gs()->y_min, "height by YFact");
    /* centred: the picked point is the middle dot */
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, cx, GraphProbe_X(GRAPH_W / 2), "the cursor X is the middle dot");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, cy, GraphProbe_Y(GRAPH_H / 2), "the cursor Y is the middle dot");
    verify_replotted(k->name);
    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_cubic);
    GraphProbe_ExpectCursorPx(GRAPH_W / 2, GRAPH_H / 2, 4, GRAPH_PROBE_YELLOW);
    GraphProbe_VerifyScreen("the cursor is on the picked point, in the middle");

    /* ENTER again zooms again at the same point */
    w = gs()->x_max - gs()->x_min;
    UiTest_Press("ENTER");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, w * xs, gs()->x_max - gs()->x_min, "again: width by XFact");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, cx, GraphProbe_X(GRAPH_W / 2), "again: at the same point");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, cy, GraphProbe_Y(GRAPH_H / 2), "again: at the same point");
    verify_replotted("zoomed again");
}

/* ---- Box: the two corners become the window (p. 3-12) --------------------- */

static void test_box(void)
{
    setup(-10, 10, -10, 10, 1, 1, 1);
    UiTest_Press("ZOOM 1");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_ZBOX, UiTest_Mode());
    press_n("LEFT", 60);    /* first corner: dot (100, 60) */
    press_n("UP", 60);
    UiTest_Press("ENTER");
    press_n("RIGHT", 140);  /* second corner: dot (240, 190) */
    press_n("DOWN", 130);

    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_cubic);
    GraphProbe_ExpectOverlayBoxPx(100, 60, 240, 190, GRAPH_PROBE_WHITE);
    GraphProbe_ExpectCursorPx(240, 190, 4, GRAPH_PROBE_YELLOW);
    GraphProbe_VerifyScreen("the box as it is drawn");

    double xmin = GraphProbe_X(100), xmax = GraphProbe_X(240);
    double ymax = GraphProbe_Y(60), ymin = GraphProbe_Y(190);
    UiTest_Press("ENTER");
    assert_window("Box", xmin, xmax, 1, ymin, ymax, 1, 1);
    verify_replotted("after ZOOM Box");
}

/* ---- Runner ------------------------------------------------------------------- */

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
    RUN_TEST(test_standard);
    RUN_TEST(test_standard_param);
    RUN_TEST(test_trig);
    RUN_TEST(test_trig_param_keeps_t);
    char name[96];
    for (int i = 0; i < (int)(sizeof k_square_windows / sizeof k_square_windows[0]); i++) {
        const double *w = k_square_windows[i];
        snprintf(name, sizeof name, "Square from %g..%g x %g..%g", w[0], w[1], w[2], w[3]);
        run_case(test_square, i, name);
    }
    RUN_TEST(test_integer);
    for (int i = 0; i < (int)(sizeof k_zooms / sizeof k_zooms[0]); i++)
        run_case(test_zoom_in_out, i, k_zooms[i].name);
    RUN_TEST(test_box);
    return UNITY_END();
}
