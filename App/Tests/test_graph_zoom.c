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
#include "ui_error.h"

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
    GraphProbe_SetY(1, CALC_SYM_NEG SQRT "(100-X^2)");
    UiTest_Press("ZOOM 5");

    char what[96];   /* room for four %g (GCC's -Wformat-truncation) */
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

/* ---- The menu, key by key (p. 3-11) --------------------------------------- */

/* An arrow and ENTER select an item, as its number does. CLEAR, ZOOM and
 * 2nd CLEAR leave for the Home screen, GRAPH for the graph; the RANGE stays
 * as it was. */
static void test_menu_keys(void)
{
    setup(-10, 10, -10, 10, 1, 1, 1);
    UiTest_Press("ZOOM DOWN DOWN ENTER");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_GRAPH_ZOOM_CURSOR, UiTest_Mode(), "DOWN DOWN ENTER: Zoom Out");
    UiTest_Press("ENTER");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, 80, gs()->x_max - gs()->x_min, "zoomed out: 4 times as wide");

    static const char *const leave[] = {"CLEAR", "ZOOM", "2nd CLEAR"};
    for (size_t i = 0; i < sizeof leave / sizeof leave[0]; i++) {
        setup(-3, 7, -1, 2, 0.5, 0.2, 1);
        UiTest_Press("ZOOM");
        UiTest_Press(leave[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), leave[i]);
        assert_window(leave[i], -3, 7, 0.5, -1, 2, 0.2, 1);
    }
    setup(-3, 7, -1, 2, 0.5, 0.2, 1);
    UiTest_Press("ZOOM GRAPH");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_GRAPH_FREE_CURSOR, UiTest_Mode(), "GRAPH");
    assert_window("GRAPH", -3, 7, 0.5, -1, 2, 0.2, 1);
}

/* ---- Set Factors (p. 3-15) -------------------------------------------------- */

/* Typing clears the value first ("The original value is cleared
 * automatically when you begin typing"), however long it was. */
static void test_factors_typing_replaces(void)
{
    setup(-10, 10, -10, 10, 1, 1, 1);
    ZoomFactors_Set(1.5, 12.5);
    UiTest_Press("ZOOM 4");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_ZOOM_FACTORS, UiTest_Mode());
    UiTest_Press("3 ENTER 7 ENTER");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-12, 3.0, ZoomFactors_GetX(), "XFact 1.5, 3 typed");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-12, 7.0, ZoomFactors_GetY(), "YFact 12.5, 7 typed");
}

/* "Position the cursor over the digit you want to change. Then type over
 * it or use DEL to delete it." */
static void test_factors_digit_cursor(void)
{
    setup(-10, 10, -10, 10, 1, 1, 1);
    ZoomFactors_Set(1.5, 2.25);
    UiTest_Press("ZOOM 4 RIGHT RIGHT 7 ENTER");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-12, 1.7, ZoomFactors_GetX(), "the 5 of 1.5 typed over");
    UiTest_Press("RIGHT RIGHT DEL ENTER");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-12, 2.5, ZoomFactors_GetY(), "a 2 of 2.25 deleted");
}

/* Moving over a factor keeps it as it is, not rounded to the digits on the
 * screen; a new value is kept when the screen is left (p. 3-15). */
static void test_factors_kept(void)
{
    setup(-10, 10, -10, 10, 1, 1, 1);
    ZoomFactors_Set(1.23456789, 2.718281828459045);
    UiTest_Press("ZOOM 4 DOWN UP ENTER ENTER");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(0, 1.23456789, ZoomFactors_GetX(), "XFact not rounded");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(0, 2.718281828459045, ZoomFactors_GetY(), "YFact not rounded");

    static const char *const leave[] = {"GRAPH", "ZOOM", "RANGE"};
    for (size_t i = 0; i < sizeof leave / sizeof leave[0]; i++) {
        ZoomFactors_Set(4, 4);
        UiTest_Press("CLEAR ZOOM 4 6");
        UiTest_Press(leave[i]);
        TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-12, 6.0, ZoomFactors_GetX(), leave[i]);
    }
}

/* ---- Leaving before ENTER (p. 3-12 to 3-14) --------------------------------- */

/* A Box half drawn, or a Zoom In cursor moved, is cancelled by another
 * screen's key or 2nd CLEAR: the RANGE is unchanged. */
static void test_cancel_before_enter(void)
{
    static const struct {
        const char *zoom, *leave;
        CalcMode_t  to;
    } k[] = {
        {"ZOOM 1", "ZOOM", MODE_GRAPH_ZOOM},
        {"ZOOM 1", "GRAPH", MODE_GRAPH_FREE_CURSOR},
        {"ZOOM 1", "2nd CLEAR", MODE_NORMAL},
        {"ZOOM 2", "TRACE", MODE_GRAPH_TRACE},
        {"ZOOM 2", "GRAPH", MODE_GRAPH_FREE_CURSOR},
        {"ZOOM 3", "2nd CLEAR", MODE_NORMAL},
        {"ZOOM 8", "RANGE", MODE_GRAPH_RANGE},
    };
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++) {
        char what[48];
        snprintf(what, sizeof what, "%s, then %s", k[i].zoom, k[i].leave);
        setup(-3, 7, -1, 2, 0.5, 0.2, 1);
        UiTest_Press(k[i].zoom);
        press_n("LEFT", 20);
        UiTest_Press("UP");
        if (k[i].zoom[5] == '1') {   /* Box: the first corner, then the box */
            UiTest_Press("ENTER");
            press_n("RIGHT", 40);
        }
        UiTest_Press(k[i].leave);
        TEST_ASSERT_EQUAL_INT_MESSAGE(k[i].to, UiTest_Mode(), what);
        assert_window(what, -3, 7, 0.5, -1, 2, 0.2, 1);
        UiTest_Press("2nd CLEAR");
    }
}

/* ---- ERROR 12 ZOOM (p. B-5) ------------------------------------------------- */

/* Zooming so far that a dot's width is outside the calculator's range
 * (1E-99 to 1E99), or too small to tell the ends of the window apart, is
 * ERROR 12 ZOOM, with no Goto; the RANGE stays as it was before that zoom. */
static void assert_error_12(const char *what, double xmin, double xmax)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_ERROR_SCREEN, UiTest_Mode(), what);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("ERROR 12 ZOOM", Error_GetText(), what);
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(0, xmin, gs()->x_min, "Xmin as before");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(0, xmax, gs()->x_max, "Xmax as before");
    UiTest_Press("1");   /* no Goto: 1 does nothing */
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_ERROR_SCREEN, UiTest_Mode(), what);
    UiTest_Press("2");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), what);
    ZoomFactors_Set(4, 4);
}

static void test_error_12(void)
{
    setup(-10, 10, -10, 10, 1, 1, 1);   /* out: 2E61 wide, then 2E121 */
    ZoomFactors_Set(1e60, 1e60);
    UiTest_Press("ZOOM 3 ENTER");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_GRAPH_ZOOM_CURSOR, UiTest_Mode(), "the first zoom is in range");
    double xmin = gs()->x_min, xmax = gs()->x_max;
    UiTest_Press("ENTER");
    assert_error_12("Zoom Out too far", xmin, xmax);

    setup(-10, 10, -10, 10, 1, 1, 1);   /* in: 2E-59 wide around 0.03 */
    ZoomFactors_Set(1e60, 1e60);
    UiTest_Press("ZOOM 2 ENTER");
    assert_error_12("Zoom In too far", -10, 10);
}

/* ---- Application: end behaviour of a rational function (p. 9-5) ----------- */

static double f_rational(double x) { return x == 2 ? (double)NAN : (x * x * x - 10 * x * x + x + 50) / (x - 2); }

/* Standard, factors 5 and 25, no tick marks, Zoom Out twice around the
 * middle: the window is 25 times wider and 625 times taller. */
static void test_end_behaviour(void)
{
    GraphProbe_Reset();
    GraphProbe_SetY(0, "(X^3-10X^2+X+50)/(X-2)");
    UiTest_Press("ZOOM 6");
    UiTest_Press("ZOOM 4 5 ENTER 2 5 ENTER");
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 5.0, ZoomFactors_GetX());
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 25.0, ZoomFactors_GetY());
    UiTest_Press("RANGE DOWN DOWN 0 DOWN DOWN DOWN 0 ENTER");
    TEST_ASSERT_DOUBLE_WITHIN(0, 0.0, gs()->x_scl);
    TEST_ASSERT_DOUBLE_WITHIN(0, 0.0, gs()->y_scl);
    UiTest_Press("ZOOM 3 ENTER ENTER");
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 500, gs()->x_max - gs()->x_min);
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 12500, gs()->y_max - gs()->y_min);
    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_rational);
    GraphProbe_Verify("zoomed out twice");
    ZoomFactors_Set(4, 4);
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
    RUN_TEST(test_menu_keys);
    RUN_TEST(test_factors_typing_replaces);
    RUN_TEST(test_factors_digit_cursor);
    RUN_TEST(test_factors_kept);
    RUN_TEST(test_cancel_before_enter);
    RUN_TEST(test_error_12);
    RUN_TEST(test_end_behaviour);
    return UNITY_END();
}
