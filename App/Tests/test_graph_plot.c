/**
 * @file    test_graph_plot.c
 * @brief   What GRAPH draws (guidebook chapters 3 and 4), checked pixel by
 *          pixel with graph_probe.h: functions, parametric equations, axes,
 *          tick marks, the grid, Xres, Connected/Dot, Sequential/Simul.
 *
 * The cases are tables: to cover another function, add a row. Each row is
 * its own Unity test, so one failure doesn't hide the others.
 */

#include "unity.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "graph_probe.h"
#include "ui_test.h"
#include "calc_state.h"

#define PI   3.14159265358979323846
#define SQRT "\xE2\x88\x9A"   /* √ */
#define Y1   "Y\xE2\x82\x81"  /* Y₁ */
#define X1T  "X\xE2\x82\x81t"  /* X₁t, as Y-VARS inserts it */
#define Y1T  "Y\xE2\x82\x81t"  /* Y₁t */
#define GTE  "\xE2\x89\xA5"     /* ≥ */

/* ---- Oracles: the functions, computed in C -------------------------------- */

static double f_x(double x) { return x; }
static double f_sq(double x) { return x * x; }
static double f_cubic(double x) { return x * x * x - 8 * x; }       /* p. 5-10 */
static double f_line(double x) { return x + 1; }
static double f_five(double x)
{
    (void)x;
    return 5;
}
static double f_sin(double x) { return sin(x); }
static double f_cos(double x) { return cos(x); }
static double f_tan(double x) { return tan(x); }
static double f_sin_deg(double x) { return sin(x * PI / 180); }
static double f_abs(double x) { return fabs(x); }
static double f_sqrt(double x) { return x < 0 ? (double)NAN : sqrt(x); }
static double f_circle_top(double x) { return 100 - x * x < 0 ? (double)NAN : sqrt(100 - x * x); }   /* p. 3-20 */
static double f_circle_bottom(double x) { return -f_circle_top(x); }
static double f_inv(double x) { return x == 0 ? (double)NAN : 1 / x; }
static double f_int(double x) { return floor(x); }
static double f_exp(double x) { return exp(x); }
static double f_ln(double x) { return x <= 0 ? (double)NAN : log(x); }
static double f_box(double x) { return (11 - 2 * x) * (8.5 - 2 * x) * x; }   /* p. 9-7 */
static double f_steep(double x) { return 50 * x; }
static double f_tiny(double x) { return 1e-7 * x; }
static double f_big(double x) { return 1e6 * x * x; }
static double f_3x(double x) { return 3 * x; }
static double f_piecewise(double x) { return x < 0 ? x * x : x + 1; }
static double f_rational(double x)   /* p. 9-5; undefined at X = 2 */
{
    return x == 2 ? (double)NAN : (x * x * x - 10 * x * x + x + 50) / (x - 2);
}

/* ---- Function graphs ----------------------------------------------------------- */

typedef struct {
    const char  *name;
    const char  *expr;
    GraphProbeFn f;
    double       win[6];   /* Xmin Xmax Ymin Ymax Xscl Yscl; all 0: standard */
    bool         degrees;
} FunctionCase;

static const FunctionCase k_functions[] = {
    {"Y=X", "X", f_x, {0}, false},
    {"Y=X^2", "X^2", f_sq, {0}, false},
    {"Y=X^3-8X", "X^3-8X", f_cubic, {0}, false},
    {"Y=5", "5", f_five, {0}, false},
    {"Y=sin X", "sin(X)", f_sin, {0}, false},
    {"Y=sin X, trig window", "sin(X)", f_sin, {-2 * PI, 2 * PI, -3, 3, PI / 2, 0.25}, false},
    {"Y=cos X, trig window", "cos(X)", f_cos, {-2 * PI, 2 * PI, -3, 3, PI / 2, 0.25}, false},
    {"Y=tan X (asymptotes)", "tan(X)", f_tan, {-2 * PI, 2 * PI, -3, 3, PI / 2, 0.25}, false},
    {"Y=sin X, degrees", "sin(X)", f_sin_deg, {-360, 360, -1.5, 1.5, 90, 0.5}, true},
    {"Y=abs X", "abs(X)", f_abs, {0}, false},
    {"Y=sqrt X (undefined left)", SQRT "(X)", f_sqrt, {0}, false},
    {"Y=sqrt(100-X^2) (p. 3-20)", SQRT "(100-X^2)", f_circle_top, {0}, false},
    {"Y=1/X (asymptote)", "1/X", f_inv, {0}, false},
    {"Y=int X (steps)", "int(X)", f_int, {0}, false},
    {"Y=e^X", "exp(X)", f_exp, {0}, false},
    {"Y=ln X", "ln(X)", f_ln, {0}, false},
    {"Y=50X (steep, off screen)", "50X", f_steep, {0}, false},
    {"piecewise, relational operators (p. 9-4)", "(X<0)X^2+(X" GTE "0)(X+1)", f_piecewise, {0}, false},
    {"rational end behaviour (p. 9-5)", "(X^3-10X^2+X+50)/(X-2)", f_rational, {0}, false},
    {"open box (p. 9-7)", "(11-2X)(8.5-2X)X", f_box, {0, 4.25, 0, 100, 1, 10}, false},
    {"Y=X+1, axes off screen", "X+1", f_line, {2, 12, 2, 12, 1, 1}, false},
    {"Y=X, window far from origin", "X", f_x, {1000, 1010, 1000, 1010, 1, 1}, false},
    {"Y=1E-7X, tiny window", "1" CALC_SYM_EE CALC_SYM_NEG "7X", f_tiny, {-1, 1, -1e-7, 1e-7, 0.5, 5e-8}, false},
    {"Y=1E6X^2, huge window", "1" CALC_SYM_EE "6X^2", f_big, {-1000, 1000, -1e12, 1e12, 100, 1e11}, false},
};
#define N_FUNCTIONS (int)(sizeof k_functions / sizeof k_functions[0])

static int  s_case;
static bool s_dot;

static void set_window(const double w[6])
{
    if (w[0] == 0 && w[1] == 0) return;   /* standard */
    Graph_SetWindow(w[0], w[1], w[2], w[3], w[4], w[5], 1);
}

/* Each function in Connected and in Dot: plotted at every column, nearest dot. */
static void test_function(void)
{
    const FunctionCase *k = &k_functions[s_case];
    GraphProbe_Reset();
    set_window(k->win);
    CalcState_Get()->degrees = k->degrees;
    Graph_SetConnectedMode(!s_dot);
    GraphProbe_SetY(0, k->expr);
    UiTest_Press("GRAPH");

    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, k->f);
    char what[96];
    snprintf(what, sizeof what, "%s, %s", k->name, s_dot ? "Dot" : "Connected");
    GraphProbe_Verify(what);
}

/* Xres 1-8 (p. 3-7, 3-8): evaluated at every Xres-th dot from the left. */
static int  s_xres;
static void test_xres(void)
{
    GraphProbe_Reset();
    Graph_SetWindow(-10, 10, -10, 10, 1, 1, s_xres);
    Graph_SetConnectedMode(!s_dot);
    GraphProbe_SetY(0, "X^3-8X");
    UiTest_Press("GRAPH");
    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_cubic);
    char what[64];
    snprintf(what, sizeof what, "Xres=%d, %s", s_xres, s_dot ? "Dot" : "Connected");
    GraphProbe_Verify(what);
}

/* ---- Axes, tick marks, grid ------------------------------------------------------- */

typedef struct {
    const char *name;
    double      win[6];
    bool        grid;
} AxesCase;

static const AxesCase k_axes[] = {
    {"standard", {-10, 10, -10, 10, 1, 1}, false},
    {"standard, grid", {-10, 10, -10, 10, 1, 1}, true},
    {"Xscl .5 Yscl 2, grid", {-10, 10, -10, 10, 0.5, 2}, true},
    {"Xscl .1 (dense ticks)", {-1, 1, -1, 1, 0.1, 0.1}, true},
    {"scales wider than the window", {-1, 1, -1, 1, 5, 5}, true},
    {"trig window, grid", {-2 * PI, 2 * PI, -3, 3, PI / 2, 0.25}, true},
    {"origin at a corner", {0, 10, 0, 10, 1, 1}, true},
    {"origin at the far corner", {-10, 0, -10, 0, 1, 1}, true},
    {"no axes in view, grid", {2, 12, 2, 12, 1, 1}, true},
    {"only the Y axis", {-5, 5, 1, 11, 1, 1}, true},
    {"lopsided", {-1, 30, -3, 4, 3, 0.5}, true},
    /* more marks than dots: one on every dot, not 2E20 of them (a hang) */
    {"scales smaller than a dot", {-1e20, 1e20, -1e20, 1e20, 1, 1}, false},
    {"scales smaller than a dot, grid", {-1e20, 1e20, -5, 5, 1, 0.01}, true},
};
#define N_AXES (int)(sizeof k_axes / sizeof k_axes[0])

static void test_axes(void)
{
    const AxesCase *k = &k_axes[s_case];
    GraphProbe_Reset();
    Graph_SetWindow(k->win[0], k->win[1], k->win[2], k->win[3], k->win[4], k->win[5], 1);
    Graph_SetGridOn(k->grid);
    UiTest_Press("GRAPH");
    GraphProbe_Begin();
    GraphProbe_Verify(k->name);
}

/* ---- Several functions ------------------------------------------------------------- */

/* Four functions, each in its own colour (p. 3-4: up to four), in
 * Sequential and in Simul: the same picture either way. */
static void test_four_functions(void)
{
    GraphProbe_Reset();
    Graph_SetSequentialMode(!s_dot);   /* s_dot doubles as "Simul" here */
    GraphProbe_SetY(0, "X");
    GraphProbe_SetY(1, "X^2");
    GraphProbe_SetY(2, "sin(X)");
    GraphProbe_SetY(3, "X^3-8X");
    UiTest_Press("GRAPH");
    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_x);
    GraphProbe_ExpectFunction(1, f_sq);
    GraphProbe_ExpectFunction(2, f_sin);
    GraphProbe_ExpectFunction(3, f_cubic);
    GraphProbe_Verify(s_dot ? "Y1-Y4, Simul" : "Y1-Y4, Sequential");
}

/* Only selected functions are graphed (p. 3-6); an empty one is skipped.
 * (A selected one in error stops graphing: test_graph_errors.) */
static void test_selection(void)
{
    GraphProbe_Reset();
    GraphProbe_SetY(0, "X^2");
    GraphProbe_SetY(1, "X");
    Graph_SetEquationEnabled(1, false);
    GraphProbe_SetY(2, "");
    GraphProbe_SetY(3, "5");
    UiTest_Press("GRAPH");
    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_sq);
    GraphProbe_ExpectFunction(3, f_five);
    GraphProbe_Verify("Y2 unselected, Y3 empty");
}

/* The circle of p. 3-20: Y2 = -Y1 uses Y1 by name. */
static void test_circle(void)
{
    GraphProbe_Reset();
    GraphProbe_SetY(0, SQRT "(100-X^2)");
    GraphProbe_SetY(1, CALC_SYM_NEG Y1);
    UiTest_Press("GRAPH");
    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_circle_top);
    GraphProbe_ExpectFunction(1, f_circle_bottom);
    GraphProbe_Verify("circle, Y2=-Y1");
}

/* Smart Graph (p. 3-8): a changed function, or a changed variable it uses,
 * is replotted; nothing of the old graph is left. */
static void test_replot(void)
{
    GraphProbe_Reset();
    GraphProbe_SetY(0, "X^2");
    UiTest_Press("GRAPH");
    GraphProbe_SetY(0, "X");
    UiTest_Press("CLEAR GRAPH");
    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_x);
    GraphProbe_Verify("Y1 changed X^2 -> X");

    CalcState_Get()->vars[0] = 3;   /* A */
    GraphProbe_SetY(0, "AX");
    UiTest_Press("GRAPH");
    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_3x);
    GraphProbe_Verify("Y1=AX, A=3");
}

/* ---- Parametric ----------------------------------------------------------------- */

static double p_circle_x(double t) { return 10 * cos(t); }
static double p_circle_y(double t) { return 10 * sin(t); }
static double p_spiral_x(double t) { return 0.5 * t * cos(t); }      /* p. 4-7 */
static double p_spiral_y(double t) { return 0.5 * t * sin(t); }
static double p_rose_x(double t) { return 11 * sin(4 * t) * cos(t); } /* p. 4-8 */
static double p_rose_y(double t) { return 11 * sin(4 * t) * sin(t); }
static double p_ball_x(double t) { return 40 * t * cos(60 * PI / 180); }   /* p. 4-6, degrees */
static double p_ball_y(double t) { return 40 * t * sin(60 * PI / 180) - 16 * t * t; }
static double p_t(double t) { return t; }
static double p_sq(double t) { return t * t; }
static double p_tan(double t) { return tan(t); }
static double p_cos(double t) { return cos(t); }
static double p_sin(double t) { return sin(t); }
static double p_cubic(double t) { return t * t * t - 2 * t + 3; }   /* p. 9-10 */

typedef struct {
    const char  *name;
    const char  *x, *y;
    GraphProbeFn fx, fy;
    double       t[3];     /* Tmin Tmax Tstep; all 0: standard */
    double       win[6];   /* all 0: standard */
    bool         degrees;
} ParamCase;

static const ParamCase k_params[] = {
    {"circle", "10cos(T)", "10sin(T)", p_circle_x, p_circle_y, {0}, {0}, false},
    {"spiral, Tmax 25 (p. 4-7)", ".5Tcos(T)", ".5Tsin(T)", p_spiral_x, p_spiral_y, {0, 25, PI / 30}, {0}, false},
    {"rose (p. 4-8)", "11sin(4T)cos(T)", "11sin(4T)sin(T)", p_rose_x, p_rose_y, {0}, {0}, false},
    {"ball, degrees (p. 4-6)", "40Tcos(60)", "40Tsin(60)-16T^2", p_ball_x, p_ball_y, {0, 2.5, 0.02}, {-5, 50, -5, 20, 5, 5}, true},
    {"parabola, Tmax not a multiple of Tstep", "T", "T^2", p_t, p_sq, {-3, 3.1, 0.4}, {0}, false},
    {"X=T Y=tan T (off screen)", "T", "tan(T)", p_t, p_tan, {-6, 6, 0.05}, {0}, false},
    {"unit circle (p. 9-11)", "cos(T)", "sin(T)", p_cos, p_sin, {0, 6.28, 0.1}, {-2, 6.28, -3, 3, 1.57, 1}, false},
    {"goes far off screen and back", "T^2", "T", p_sq, p_t, {-8, 8, 0.25}, {0}, false},
};
#define N_PARAMS (int)(sizeof k_params / sizeof k_params[0])

static void test_parametric(void)
{
    const ParamCase *k = &k_params[s_case];
    GraphProbe_Reset();
    Graph_SetParamMode(true);
    if (k->t[2] != 0) Graph_SetParamWindow(k->t[0], k->t[1], k->t[2]);
    set_window(k->win);
    CalcState_Get()->degrees = k->degrees;
    Graph_SetConnectedMode(!s_dot);
    GraphProbe_SetParam(0, k->x, k->y);
    UiTest_Press("GRAPH");
    GraphProbe_Begin();
    GraphProbe_ExpectParametric(0, k->fx, k->fy);
    char what[96];
    snprintf(what, sizeof what, "%s, %s", k->name, s_dot ? "Dot" : "Connected");
    GraphProbe_Verify(what);
}

/* Three pairs, each in its own colour (p. 4-2). */
static double p_small_x(double t) { return 4 * cos(t); }
static double p_small_y(double t) { return 4 * sin(t); }
static double p_line_y(double t) { return t / 2 - 8; }
static void   test_three_pairs(void)
{
    GraphProbe_Reset();
    Graph_SetParamMode(true);
    Graph_SetSequentialMode(!s_dot);
    GraphProbe_SetParam(0, "10cos(T)", "10sin(T)");
    GraphProbe_SetParam(1, "4cos(T)", "4sin(T)");
    GraphProbe_SetParam(2, "T", "T/2-8");
    UiTest_Press("GRAPH");
    GraphProbe_Begin();
    GraphProbe_ExpectParametric(0, p_circle_x, p_circle_y);
    GraphProbe_ExpectParametric(1, p_small_x, p_small_y);
    GraphProbe_ExpectParametric(2, p_t, p_line_y);
    GraphProbe_Verify(s_dot ? "three pairs, Simul" : "three pairs, Sequential");
}

/* The inverse of a relation (p. 9-10): X₂t=Y₁t, Y₂t=X₁t use pair 1 by name,
 * at the same T, and X₃t=T, Y₃t=T is the line of symmetry. */
static void test_inverse(void)
{
    GraphProbe_Reset();
    Graph_SetParamMode(true);
    Graph_SetSequentialMode(false);
    Graph_SetParamWindow(-10, 10, 0.1);
    set_window((const double[6]){-15, 15, -10, 10, 1, 1});
    GraphProbe_SetParam(0, "T", "T^3-2T+3");
    GraphProbe_SetParam(1, Y1T, X1T);
    GraphProbe_SetParam(2, "T", "T");
    UiTest_Press("GRAPH");
    GraphProbe_Begin();
    GraphProbe_ExpectParametric(0, p_t, p_cubic);
    GraphProbe_ExpectParametric(1, p_cubic, p_t);
    GraphProbe_ExpectParametric(2, p_t, p_t);
    GraphProbe_Verify("inverse of a relation (p. 9-10)");
}

/* ---- The screen --------------------------------------------------------------------- */

/* GRAPH shows the graph and nothing else: no cursor and no coordinates
 * until an arrow key is pressed (p. 3-9). */
static void test_screen_shows_graph(void)
{
    GraphProbe_Reset();
    GraphProbe_SetY(0, "X^3-8X");
    UiTest_Press("GRAPH");
    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_cubic);
    GraphProbe_VerifyScreen("GRAPH, before any arrow key");
}

/* ---- Runner ---------------------------------------------------------------------------- */

void setUp(void) {}
void tearDown(void) {}

/* Run @p fn once per case, each as its own Unity test named after the case. */
static char s_names[256][96];
static int  s_nnames;
static void run_case(void (*fn)(void), int i, bool dot, const char *name)
{
    s_case  = i;
    s_dot   = dot;
    char *n = s_names[s_nnames++ % 256];
    snprintf(n, sizeof s_names[0], "%s", name);
    UnityDefaultTestRun(fn, n, __LINE__);
}

int main(void)
{
    UNITY_BEGIN();
    char name[96];
    for (int i = 0; i < N_FUNCTIONS; i++)
        for (int dot = 0; dot <= 1; dot++) {
            snprintf(name, sizeof name, "function: %s, %s", k_functions[i].name, dot ? "Dot" : "Connected");
            run_case(test_function, i, dot, name);
        }
    for (s_xres = 1; s_xres <= 8; s_xres++)
        for (int dot = 0; dot <= 1; dot++) {
            snprintf(name, sizeof name, "Xres %d, %s", s_xres, dot ? "Dot" : "Connected");
            run_case(test_xres, 0, dot, name);
        }
    for (int i = 0; i < N_AXES; i++) {
        snprintf(name, sizeof name, "axes: %s", k_axes[i].name);
        run_case(test_axes, i, false, name);
    }
    run_case(test_four_functions, 0, false, "four functions, Sequential");
    run_case(test_four_functions, 0, true, "four functions, Simul");
    RUN_TEST(test_selection);
    RUN_TEST(test_circle);
    RUN_TEST(test_replot);
    for (int i = 0; i < N_PARAMS; i++)
        for (int dot = 0; dot <= 1; dot++) {
            snprintf(name, sizeof name, "parametric: %s, %s", k_params[i].name, dot ? "Dot" : "Connected");
            run_case(test_parametric, i, dot, name);
        }
    run_case(test_three_pairs, 0, false, "three pairs, Sequential");
    run_case(test_three_pairs, 0, true, "three pairs, Simul");
    RUN_TEST(test_inverse);
    RUN_TEST(test_screen_shows_graph);
    return UNITY_END();
}
