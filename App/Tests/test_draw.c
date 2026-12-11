/**
 * @file    test_draw.c
 * @brief   DRAW (guidebook chapter 5), STAT DRAW (p. 7-14) and "Smart Graph"
 *          (p. 3-8), pressed on the whole calculator and read off the screen.
 *
 * A drawing is part of the graph: it stays until ClrDraw, or until a change
 * Smart Graph lists (MODE, a function, selecting one, a variable a function
 * uses, RANGE) makes GRAPH replot. Otherwise GRAPH shows the graph as it was.
 */

#include "unity.h"
#include <string.h>
#include "ui_test.h"
#include <math.h>
#include <stdio.h>
#include "graph.h"
#include "graph_coord.h"
#include "graph_probe.h"
#include "ui_stat.h"
#include "prgm_exec.h"
#include "calc_state.h"
#include "ui_error.h"
#include "expr_editor.h"

#define WHITE 0xFFFFu

/* Standard window, no functions, no drawings, home screen. */
static void setup(void) { GraphProbe_Reset(); }

/* The screen pixel at a point of the graph (x, y). */
static uint16_t at(double x, double y)
{
    return UiTest_Pixel(Graph_MathXToPx(x), Graph_MathYToPx(y));
}

/* The screen pixel where Y1 = f(x) is plotted, in the column of x. */
static uint16_t on_curve(double x, double slope)
{
    const GraphState_t *gs = Graph_GetState();
    int32_t             px = graph_coord_math_x_to_px(gs, x);
    double              xc = graph_coord_px_to_math_x(gs, px);
    return UiTest_Pixel(px, graph_coord_math_y_to_px(gs, slope * xc));
}

static void type_line(void) { UiTest_Press("2nd PRGM 2 (-) 5 ALPHA . (-) 5 ALPHA . 5 ALPHA . 5 ) ENTER"); }

/* Line( from the Home screen draws on the graph and shows it (p. 5-3, 5-5);
 * the line is still there after GRAPH, cursor moves, TRACE and going home. */
static void test_line_stays_on_graph(void)
{
    setup();
    type_line();
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, at(5, 5), "the graph is shown with the line");
    TEST_ASSERT_EQUAL_HEX16(WHITE, at(-5, -5));

    UiTest_Press("CLEAR GRAPH");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, at(5, 5), "GRAPH again: nothing changed, no replot");
    UiTest_Press("RIGHT RIGHT UP");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, at(-5, -5), "the cursor moving leaves the line");
    UiTest_Press("CLEAR 2nd CLEAR GRAPH");
    TEST_ASSERT_EQUAL_HEX16(WHITE, at(5, 5));
}

/* A graph shown by a Home instruction is left by the next key: 2nd QUIT,
 * CLEAR or ENTER go back to the Home screen, a key that types types there,
 * not on a line hidden under the graph; the arrow keys move the free cursor
 * on it, the drawing kept (p. 5-3: "Press [2nd][QUIT] to return to the
 * Home screen"). */
static void test_keys_under_a_home_plot(void)
{
    setup();
    type_line();
    TEST_ASSERT_TRUE(Graph_IsVisible());
    UiTest_Press("2");
    TEST_ASSERT_FALSE_MESSAGE(Graph_IsVisible(), "2: back to the Home screen");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("2", ExprEditor_GetBuf(), "and typed there");

    static const char *const leave[] = {"CLEAR", "ENTER", "2nd CLEAR"};
    for (int i = 0; i < 3; i++) {
        UiTest_Press("CLEAR");
        type_line();
        UiTest_Press(leave[i]);
        TEST_ASSERT_FALSE_MESSAGE(Graph_IsVisible(), leave[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), leave[i]);
        TEST_ASSERT_EQUAL_STRING_MESSAGE("", ExprEditor_GetBuf(), leave[i]);
    }

    type_line();
    UiTest_Press("RIGHT");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_GRAPH_FREE_CURSOR, UiTest_Mode(), "RIGHT: the free cursor");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, at(5, 5), "the line kept");
}

/* ClrDraw erases drawings; the next GRAPH shows the graph without them (p. 5-4). */
static void test_clrdraw(void)
{
    setup();
    type_line();
    UiTest_Press("CLEAR 2nd PRGM 1 ENTER GRAPH");
    TEST_ASSERT_EQUAL_HEX16(0, at(5, 5));
}

/* ClrDraw picked from the DRAW menu over a graph erases the drawings at
 * once and goes back to the graph: there is no line to copy it to
 * (MENU_SPECS "DRAW menu"). */
static void test_clrdraw_from_the_graph(void)
{
    setup();
    type_line();
    UiTest_Press("RIGHT");   /* the free cursor on the graph */
    TEST_ASSERT_EQUAL_HEX16(WHITE, at(5, 5));
    UiTest_Press("2nd PRGM 1");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_FREE_CURSOR, UiTest_Mode());
    TEST_ASSERT_TRUE(Graph_IsVisible());
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(0, at(5, 5), "the line is gone at once");
    UiTest_Press("2nd CLEAR GRAPH");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(0, at(5, 5), "and stays gone");
}

/* CLEAR leaves the DRAW menu for the screen where you were (p. 1-18): the
 * Home line as it was, or the graph with its drawings. */
static void test_clear_leaves_draw(void)
{
    setup();
    UiTest_Press("CLEAR 2 2nd PRGM CLEAR");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("2", ExprEditor_GetBuf());

    UiTest_Press("CLEAR");
    type_line();
    UiTest_Press("RIGHT 2nd PRGM CLEAR");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_FREE_CURSOR, UiTest_Mode());
    TEST_ASSERT_TRUE(Graph_IsVisible());
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, at(5, 5), "the line kept");

    UiTest_Press("Y= 1 GRAPH TRACE 2nd PRGM CLEAR");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_TRACE, UiTest_Mode());
    TEST_ASSERT_TRUE(Graph_IsVisible());
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, at(5, 1), "Y1=1 on the screen");
}

/* A change to Y= replots, which erases drawings (p. 5-3). */
static void test_replot_erases(void)
{
    setup();
    type_line();
    UiTest_Press("CLEAR Y= 1 GRAPH");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(0, at(5, 5), "Y1 changed: replotted, the line is gone");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, at(5, 1), "Y1=1 is plotted");
}

/* A variable a selected function uses: storing to it replots with the new
 * value (p. 3-8). One no function uses changes nothing, drawings stay. */
static void test_variables(void)
{
    setup();
    UiTest_Press("1 STO MATH ENTER Y= ALPHA MATH X|T GRAPH");
    TEST_ASSERT_EQUAL_HEX16(WHITE, on_curve(5, 1));
    UiTest_Press("2nd CLEAR 3 STO MATH ENTER GRAPH");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, on_curve(3, 3), "A changed: Y1=AX replotted with A=3");
    TEST_ASSERT_EQUAL_HEX16(0, on_curve(5, 1));

    UiTest_Press("2nd CLEAR");
    type_line();
    UiTest_Press("CLEAR 7 STO MATRX ENTER GRAPH");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, at(-5, -5), "B is not used by Y1: no replot");
}

/* PT-Off turns off whatever is at the point, an axis included; PT-Chg
 * reverses it (p. 5-6). */
static void test_points(void)
{
    setup();
    UiTest_Press("GRAPH");
    uint16_t axis = at(5, 0);
    TEST_ASSERT_NOT_EQUAL_MESSAGE(0, axis, "the X axis is drawn at (5,0)");

    UiTest_Press("CLEAR 2nd PRGM 4 5 ALPHA . 0 ) ENTER");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(0, at(5, 0), "PT-Off on the axis");
    UiTest_Press("CLEAR 2nd PRGM 5 5 ALPHA . 0 ) ENTER");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, at(5, 0), "PT-Chg turns it on");
    UiTest_Press("CLEAR 2nd PRGM 3 2 ALPHA . 2 ) ENTER");
    TEST_ASSERT_EQUAL_HEX16(WHITE, at(2, 2));
    UiTest_Press("CLEAR 2nd PRGM 5 2 ALPHA . 2 ) ENTER");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(0, at(2, 2), "PT-Chg turns it off");
}

/* DRAW from the graph: PT-On( at the cursor; the point survives TRACE. */
static void test_point_from_graph(void)
{
    setup();
    strcpy(Graph_GetEquationBuf(0), "X");
    Graph_SetEquationEnabled(0, true);
    UiTest_Press("GRAPH 2nd PRGM 3");
    for (int i = 0; i < 20; i++)
        UiTest_Press("RIGHT");
    UiTest_Press("ENTER GRAPH");
    UiTest_Press("TRACE RIGHT");
    int32_t px = GRAPH_W / 2 + 20, py = GRAPH_H / 2;
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, UiTest_Pixel(px, py), "the point is still there during TRACE");
}

/* Scatter plots the data on the graph of the selected functions (p. 7-14);
 * it stays until ClrDraw. */
static void test_scatter(void)
{
    setup();
    strcpy(Graph_GetEquationBuf(0), "X");
    Graph_SetEquationEnabled(0, true);
    StatData_t d = {0};
    d.list_x[0]  = 5;
    d.list_y[0]  = -5;
    d.list_len   = 1;
    Stat_SetData(&d);

    UiTest_Press("2nd MATRX RIGHT 2 ENTER");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, at(5, -5), "the data point");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, on_curve(-5, 1), "Y1 is plotted under it");
    UiTest_Press("CLEAR GRAPH");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, at(5, -5), "still there after GRAPH");
    UiTest_Press("CLEAR 2nd PRGM 1 ENTER GRAPH");
    TEST_ASSERT_EQUAL_HEX16(0, at(5, -5));
}

/* Shade(X+1,X^3-8X), the guidebook's example on p. 5-10: shaded where X+1
 * is below X^3-8X, and it stays after GRAPH. */
static void test_shade(void)
{
    setup();
    UiTest_Press("2nd PRGM 7 X|T + 1 ALPHA . X|T ^ 3 - 8 X|T ) ENTER");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(0x8410, at(-2, 3), "x=-2: between -1 and 8, shaded");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(0, at(1, -3), "x=1: X+1 is above, not shaded");
    UiTest_Press("CLEAR GRAPH");
    TEST_ASSERT_EQUAL_HEX16(0x8410, at(-2, 3));
}

/* DrawF X^2 draws on the graph with Y1 (p. 5-7, 9-7). */
static void test_drawf(void)
{
    setup();
    strcpy(Graph_GetEquationBuf(0), "X");
    Graph_SetEquationEnabled(0, true);
    UiTest_Press("2nd PRGM 6 X|T x^2 ENTER");
    const GraphState_t *gs = Graph_GetState();
    int32_t             px = graph_coord_math_x_to_px(gs, 2);
    double              xc = graph_coord_px_to_math_x(gs, px);
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, UiTest_Pixel(px, graph_coord_math_y_to_px(gs, xc * xc)), "X^2 drawn");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, on_curve(-5, 1), "Y1 is plotted too");
}


/* ---- Exact pictures (graph_probe.h) ------------------------------------------ */

static double f_x(double x) { return x; }
static double f_sq(double x) { return x * x; }
static double f_sin3(double x) { return 3 * sin(x); }
static double f_line(double x) { return x + 1; }
static double f_cubic(double x) { return x * x * x - 8 * x; }
static double f_two(double x)
{
    (void)x;
    return 2;
}
static double f_neg_sq(double x) { return -x * x / 4; }

/* Line( from the Home screen (p. 5-5): the keys for its four arguments, and
 * the line it should draw. Ends off the screen are clipped, not moved. */
typedef struct {
    const char *name;
    const char *args;   /* keys after "Line(" */
    double      x1, y1, x2, y2;
} LineCase;

static const LineCase k_lines[] = {
    {"diagonal", "(-) 5 ALPHA . (-) 5 ALPHA . 5 ALPHA . 5 )", -5, -5, 5, 5},
    {"shallow", "(-) 9 ALPHA . 1 ALPHA . 8 ALPHA . 3 )", -9, 1, 8, 3},
    {"steep", "1 ALPHA . (-) 9 ALPHA . 2 ALPHA . 9 )", 1, -9, 2, 9},
    {"one end off the screen", "0 ALPHA . 0 ALPHA . 2 0 ALPHA . 5 )", 0, 0, 20, 5},
    {"both ends off the screen", "(-) 2 0 ALPHA . (-) 1 5 ALPHA . 2 0 ALPHA . 1 5 )", -20, -15, 20, 15},
    {"horizontal, through", "(-) 3 0 ALPHA . 4 ALPHA . 3 0 ALPHA . 4 )", -30, 4, 30, 4},
    {"vertical", "3 ALPHA . (-) 3 0 ALPHA . 3 ALPHA . 3 0 )", 3, -30, 3, 30},
    {"all off the screen", "1 1 ALPHA . 1 1 ALPHA . 1 2 ALPHA . 1 5 )", 11, 11, 12, 15},
};
static int s_case;

static void test_line_exact(void)
{
    const LineCase *k = &k_lines[s_case];
    setup();
    UiTest_Press("2nd PRGM 2");
    UiTest_Press(k->args);
    UiTest_Press("ENTER");
    GraphProbe_Begin();
    GraphProbe_ExpectLine(k->x1, k->y1, k->x2, k->y2, WHITE);
    GraphProbe_Verify(k->name);
    GraphProbe_VerifyScreen(k->name);
}

/* A point off the screen is not drawn, not moved to the edge (p. 5-6). */
static void test_point_off_screen(void)
{
    setup();
    UiTest_Press("2nd PRGM 3 1 5 ALPHA . 2 ) ENTER");    /* PT-On(15,2) */
    UiTest_Press("CLEAR 2nd PRGM 3 3 ALPHA . 2 ) ENTER"); /* PT-On(3,2) */
    GraphProbe_Begin();
    GraphProbe_ExpectPoint(3, 2, WHITE);
    GraphProbe_Verify("PT-On(15,2) draws nothing; PT-On(3,2) a dot");
}

/* DrawF draws a function as the graph draws one: Connected (p. 5-7). */
static void test_drawf_exact(void)
{
    setup();
    GraphProbe_SetY(0, "X");
    UiTest_Press("2nd PRGM 6 3 SIN X|T ENTER");
    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_x);
    GraphProbe_ExpectDrawF(f_sin3, WHITE);
    GraphProbe_Verify("DrawF 3sin X over Y1=X");
}

/* Shade( (p. 5-8): the two functions, and every res-th column filled where
 * lower < upper, between Xbeg and Xend; res defaults to Xres. */
typedef struct {
    const char  *name;
    const char  *args;   /* keys after "Shade(" */
    GraphProbeFn lower, upper;
    int          res;
    double       xbeg, xend;
    int          xres;   /* RANGE Xres */
} ShadeCase;

static const ShadeCase k_shades[] = {
    {"Shade(X+1,X^3-8X) (p. 5-10)", "X|T + 1 ALPHA . X|T ^ 3 - 8 X|T )", f_line, f_cubic, 1, -10, 10, 1},
    {"default resolution is Xres", "X|T + 1 ALPHA . X|T ^ 3 - 8 X|T )", f_line, f_cubic, 3, -10, 10, 3},
    {"resolution 4", "(-) X|T x^2 / 4 ALPHA . 2 ALPHA . 4 )", f_neg_sq, f_two, 4, -10, 10, 1},
    {"from Xbeg to Xend", "(-) X|T x^2 / 4 ALPHA . 2 ALPHA . 1 ALPHA . (-) 3 ALPHA . 5 )", f_neg_sq, f_two, 1, -3, 5, 1},
};

static void test_shade_exact(void)
{
    const ShadeCase *k = &k_shades[s_case];
    setup();
    Graph_SetWindow(-10, 10, -10, 10, 1, 1, k->xres);
    UiTest_Press("2nd PRGM 7");
    UiTest_Press(k->args);
    UiTest_Press("ENTER");
    GraphProbe_Begin();
    GraphProbe_ExpectShade(k->lower, k->upper, k->res, k->xbeg, k->xend, GRAPH_PROBE_SHADE);
    GraphProbe_Verify(k->name);
}

/* STAT DRAW (p. 7-15). */
static const double k_data_x[] = {-8, -5, -1, 0, 3, 3.5, 6, 15, 9};
static const double k_data_y[] = {2, -4, 7, 0, 1, -9, 5, 3, 11};
#define N_DATA (int)(sizeof k_data_x / sizeof k_data_x[0])

static void set_data(void)
{
    StatData_t d = {0};
    for (int i = 0; i < N_DATA; i++) {
        d.list_x[i] = k_data_x[i];
        d.list_y[i] = k_data_y[i];
    }
    d.list_len = N_DATA;
    Stat_SetData(&d);
}

/* Scatter: each point a + mark, over the graph of the selected functions;
 * a point off the screen is not drawn. */
static void test_scatter_exact(void)
{
    setup();
    GraphProbe_SetY(0, "X^2");
    set_data();
    UiTest_Press("2nd MATRX RIGHT 2 ENTER");
    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_sq);
    for (int i = 0; i < N_DATA; i++)
        GraphProbe_ExpectCrossPx(GraphProbe_Col(k_data_x[i]), GraphProbe_Row(k_data_y[i]), 1, WHITE);
    GraphProbe_Verify("Scatter over Y1=X^2");
}

/* xyLine: the points joined in their order, ends off the screen clipped. */
static void test_xyline_exact(void)
{
    setup();
    set_data();
    UiTest_Press("2nd MATRX RIGHT 3 ENTER");
    GraphProbe_Begin();
    for (int i = 0; i < N_DATA; i++) {
        GraphProbe_ExpectCrossPx(GraphProbe_Col(k_data_x[i]), GraphProbe_Row(k_data_y[i]), 1, WHITE);
        if (i > 0) GraphProbe_ExpectLine(k_data_x[i - 1], k_data_y[i - 1], k_data_x[i], k_data_y[i], WHITE);
    }
    GraphProbe_Verify("xyLine");
}

/* Hist (p. 7-15): bars Xscl wide on multiples of Xscl, a value on an edge
 * counted in the bar to its right, each X counted Y times: in one-variable
 * data Y is the frequency (p. 7-3). Where the book is silent this pins
 * what the code does: the tallest bar reaches Ymax, and a value outside the
 * window counts in the bar at that edge. */
typedef struct {
    const char *name;
    double      xscl;
    double      x[6], f[6];
} HistCase;

static const HistCase k_hists[] = {
    {"Hist, Xscl 2", 2, {-8, -5, -1, 3, 3.5, 6}, {2, 1, 3, 1, 4, 2}},
    {"Hist, values on edges go right", 2, {-8, -6, 0, 2, 4, 4}, {1, 1, 1, 1, 1, 1}},
    {"Hist, frequency 0 is no bar", 1, {-3, 2, 5, 7, 8, 9}, {5, 0, 1, 0, 2, 1}},
    {"Hist, outside the window", 5, {-30, -2, 1, 6, 12, 40}, {1, 1, 2, 1, 1, 3}},
};

static void test_histogram_exact(void)
{
    const HistCase *k = &k_hists[s_case];
    setup();
    Graph_SetWindow(-10, 10, -10, 10, k->xscl, 1, 1);
    StatData_t d = {0};
    for (int i = 0; i < 6; i++) {
        d.list_x[i] = k->x[i];
        d.list_y[i] = k->f[i];
    }
    d.list_len = 6;
    Stat_SetData(&d);
    UiTest_Press("2nd MATRX RIGHT 1 ENTER");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), "no error");

    int    n        = (int)ceil(20 / k->xscl);
    double freq[40] = {0}, most = 0;
    for (int i = 0; i < 6; i++) {
        int b = (int)floor((k->x[i] + 10) / k->xscl);
        freq[b < 0 ? 0 : b >= n ? n - 1
                                : b] += k->f[i];
    }
    for (int b = 0; b < n; b++)
        most = freq[b] > most ? freq[b] : most;
    GraphProbe_Begin();
    for (int b = 0; b < n; b++) {
        if (freq[b] == 0) continue;
        double left = -10 + k->xscl * b, top = -10 + 20.0 * freq[b] / most;
        GraphProbe_ExpectRectPx(GraphProbe_Col(left), GraphProbe_Row(top), GraphProbe_Col(left + k->xscl) - 1,
                                GRAPH_H - 1, WHITE);
    }
    GraphProbe_Verify(k->name);
}

/* More than 36 bars, or Xscl 0, is ERROR 16 INVALID (p. B-6). */
static void test_histogram_too_many_bars(void)
{
    setup();
    set_data();
    Graph_SetWindow(-10, 10, -10, 10, 20.0 / 37, 1, 1);
    UiTest_Press("2nd MATRX RIGHT 1 ENTER");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_ERROR_SCREEN, UiTest_Mode(), "37 bars: ERROR 16");

    setup();
    set_data();
    Graph_SetWindow(-10, 10, -10, 10, 20.0 / 36, 1, 1);
    UiTest_Press("2nd MATRX RIGHT 1 ENTER");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), "36 bars are fine");
}

/* Line( from the graph (p. 5-5): after the first ENTER the line follows the
 * cursor; the second ENTER draws it into the graph. */
static void test_line_from_graph(void)
{
    setup();
    GraphProbe_SetY(0, "X");
    UiTest_Press("GRAPH 2nd PRGM 2");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_DRAW_CURSOR, UiTest_Mode());
    for (int i = 0; i < 30; i++)
        UiTest_Press("LEFT");
    UiTest_Press("ENTER");                         /* from dot (130, 120) */
    for (int i = 0; i < 70; i++)
        UiTest_Press("RIGHT");
    for (int i = 0; i < 50; i++)
        UiTest_Press("UP");   /* to dot (200, 70) */

    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_x);
    GraphProbe_ExpectOverlayLinePx(130, 120, 200, 70, WHITE);
    GraphProbe_ExpectCursorPx(200, 70, 4, GRAPH_PROBE_YELLOW);
    GraphProbe_VerifyScreen("Line( preview");

    UiTest_Press("ENTER");
    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_x);
    GraphProbe_ExpectLinePx(130, 120, 200, 70, WHITE);
    GraphProbe_Verify("Line( drawn on the graph");
}

/* ---- DRAW instructions in a program (p. 5-2, 8-4) ---------------------------- */

/* Run program 1 with @p body from the Home screen; it ends by storing 1 to A,
 * so A says whether it ran to the end without an error. */
static void run_program(const char *body)
{
    char full[256];
    snprintf(full, sizeof full, "%s\n1→A", body);
    Prgm_ClearSlot(0);
    Prgm_SetName(0, "D");
    Prgm_SetBody(0, full);
    CalcState_Get()->vars['A' - 'A'] = 0.0;
    UiTest_Press("CLEAR PRGM 1 ENTER");
    TEST_ASSERT_FALSE_MESSAGE(Prgm_IsRunning(), "the program ended");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(1.0, CalcState_Get()->vars['A' - 'A'], "it ran to the end, no error");
}

/* A program ending on DispGraph leaves its graph on the screen (p. 8-14,
 * 9-20); the next key leaves it, as above. */
static void test_program_ends_on_its_graph(void)
{
    setup();
    run_program("DispGraph");
    TEST_ASSERT_TRUE_MESSAGE(Graph_IsVisible(), "the graph stays");
    UiTest_Press("3");
    TEST_ASSERT_FALSE(Graph_IsVisible());
    TEST_ASSERT_EQUAL_STRING("3", ExprEditor_GetBuf());
}

/* Each DRAW instruction draws from a program as from the Home screen, and
 * the program goes on to its next line. */
static void test_program_draws(void)
{
    setup();
    UiTest_Press("GRAPH");
    TEST_ASSERT_NOT_EQUAL(0, at(5, 0));
    run_program("Line(" CALC_SYM_NEG "5," CALC_SYM_NEG "5,5,5)\nPT-On(2," CALC_SYM_NEG "3)\nPT-Off(5,0)\nPT-Chg(" CALC_SYM_NEG "4,6)\nDrawF X²");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, at(-5, -5), "Line(");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, at(2, -3), "PT-On(");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(0, at(5, 0), "PT-Off( on the axis");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, at(-4, 6), "PT-Chg(");
    const GraphState_t *gs = Graph_GetState();
    int32_t             px = graph_coord_math_x_to_px(gs, 2);
    double              xc = graph_coord_px_to_math_x(gs, px);
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, UiTest_Pixel(px, graph_coord_math_y_to_px(gs, xc * xc)), "DrawF");
}

static void test_program_shades(void)
{
    setup();
    run_program("Shade(X+1,X^3-8X)");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(0x8410, at(-2, 3), "x=-2: between -1 and 8, shaded");
    TEST_ASSERT_EQUAL_HEX16(0, at(1, -3));
}

/* ClrDraw in a program erases the drawings (p. 5-4). */
static void test_program_clrdraw(void)
{
    setup();
    type_line();
    run_program("ClrDraw");
    UiTest_Press("CLEAR GRAPH");
    TEST_ASSERT_EQUAL_HEX16(0, at(5, 5));
}

/* ClrDraw while the program's graph is on the screen erases the drawings
 * there and then, not only the next time the graph is shown. */
static void test_program_clrdraw_on_its_graph(void)
{
    setup();
    run_program("Line(" CALC_SYM_NEG "5," CALC_SYM_NEG "5,5,5)\nClrDraw");
    TEST_ASSERT_TRUE_MESSAGE(Graph_IsVisible(), "the graph stays");
    TEST_ASSERT_EQUAL_HEX16(0, at(5, 5));
}

/* ---- Errors (p. 5-5 to 5-9, B-4) -------------------------------------------- */

/* A DRAW instruction that can't be carried out is an error, as any other
 * entry is: the wrong number of arguments or a stray ')' is ERROR 06 SYNTAX
 * ("misplaced arguments or parentheses", p. B-4); an argument that fails
 * gives its own error; a Shade( resolution outside the integers 1 to 8
 * (p. 5-8) is ERROR 16 INVALID, as Xres is (p. B-6). Nothing is drawn. */
typedef struct {
    const char *keys, *error;
} DrawError;

#define C "ALPHA . "
static const DrawError k_draw_errors[] = {
    {"2nd PRGM 2 1 " C "2 " C "3 )", "ERROR 06 SYNTAX"},                 /* Line(1,2,3) */
    {"2nd PRGM 2 1 " C "2 " C "3 " C "4 " C "5 )", "ERROR 06 SYNTAX"},   /* five */
    {"2nd PRGM 2 1 " C C "3 " C "4 )", "ERROR 06 SYNTAX"},              /* an empty one */
    {"2nd PRGM 3 1 )", "ERROR 06 SYNTAX"},                               /* PT-On(1) */
    {"2nd PRGM 3 1 " C "1 ) 2", "ERROR 06 SYNTAX"},                      /* PT-On(1,1)2 */
    {"2nd PRGM 3 1 / 0 " C "1 )", "ERROR 02 MATH"},                      /* PT-On(1/0,1) */
    {"2nd PRGM 4 1 " C "2nd x^2 (-) 1 )", "ERROR 03 MATH"},              /* PT-Off(1,√-1) */
    {"2nd PRGM 5 1 " C "1 + )", "ERROR 06 SYNTAX"},                       /* PT-Chg(1,1+) */
    {"2nd PRGM 6 )", "ERROR 06 SYNTAX"},                                  /* DrawF ) */
    {"2nd PRGM 7 X|T )", "ERROR 06 SYNTAX"},                              /* Shade(X) */
    {"2nd PRGM 7 X|T " C "X|T + )", "ERROR 06 SYNTAX"},                   /* Shade(X,X+) */
    {"2nd PRGM 7 X|T " C "X|T + 1 " C "9 )", "ERROR 16 INVALID"},         /* resolution 9 */
    {"2nd PRGM 7 X|T " C "X|T + 1 " C "0 )", "ERROR 16 INVALID"},         /* resolution 0 */
    {"2nd PRGM 7 X|T " C "X|T + 1 " C "2 . 5 )", "ERROR 16 INVALID"},     /* resolution 2.5 */
    {"2nd PRGM 7 X|T " C "X|T + 1 " C "2 " C "1 / 0 )", "ERROR 02 MATH"}, /* Xbeg 1/0 */
    {"2nd PRGM 7 X|T " C "X|T + 1 " C "2 " C "1 " C "2 " C "3 )", "ERROR 06 SYNTAX"}, /* six */
};
#undef C

static void test_draw_errors(void)
{
    const DrawError *k = &k_draw_errors[s_case];
    setup();
    UiTest_Press("CLEAR");
    UiTest_Press(k->keys);
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_ERROR_SCREEN, UiTest_Mode(), k->keys);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(k->error, Error_GetText(), k->keys);
    UiTest_Press("2");   /* Quit */
}

/* RANGE that can't be graphed is ERROR 11 RANGE from a DRAW instruction too. */
static void test_draw_range_error(void)
{
    setup();
    Graph_SetWindow(5, -5, -10, 10, 1, 1, 1);
    type_line();
    TEST_ASSERT_EQUAL_INT(MODE_ERROR_SCREEN, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("ERROR 11 RANGE", Error_GetText());
}

/* In a program the error stops it at that line (p. 8-7). */
static void test_program_draw_error(void)
{
    setup();
    Prgm_ClearSlot(0);
    Prgm_SetName(0, "D");
    Prgm_SetBody(0, "Line(1,2,3)\n1→A");
    CalcState_Get()->vars['A' - 'A'] = 0.0;
    UiTest_Press("CLEAR PRGM 1 ENTER");
    TEST_ASSERT_FALSE(Prgm_IsRunning());
    TEST_ASSERT_EQUAL_INT(MODE_ERROR_SCREEN, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("ERROR 06 SYNTAX", Error_GetText());
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(0.0, CalcState_Get()->vars['A' - 'A'], "stopped before 1→A");
}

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
    RUN_TEST(test_line_stays_on_graph);
    RUN_TEST(test_keys_under_a_home_plot);
    RUN_TEST(test_program_ends_on_its_graph);
    RUN_TEST(test_clrdraw);
    RUN_TEST(test_clrdraw_from_the_graph);
    RUN_TEST(test_clear_leaves_draw);
    RUN_TEST(test_replot_erases);
    RUN_TEST(test_variables);
    RUN_TEST(test_points);
    RUN_TEST(test_point_from_graph);
    RUN_TEST(test_scatter);
    RUN_TEST(test_shade);
    RUN_TEST(test_drawf);
    RUN_TEST(test_program_draws);
    RUN_TEST(test_program_shades);
    RUN_TEST(test_program_clrdraw);
    RUN_TEST(test_program_clrdraw_on_its_graph);
    char name[96];
    for (int i = 0; i < (int)(sizeof k_lines / sizeof k_lines[0]); i++) {
        snprintf(name, sizeof name, "Line( %s", k_lines[i].name);
        run_case(test_line_exact, i, name);
    }
    RUN_TEST(test_point_off_screen);
    RUN_TEST(test_drawf_exact);
    for (int i = 0; i < (int)(sizeof k_shades / sizeof k_shades[0]); i++)
        run_case(test_shade_exact, i, k_shades[i].name);
    RUN_TEST(test_scatter_exact);
    RUN_TEST(test_xyline_exact);
    for (int i = 0; i < (int)(sizeof k_hists / sizeof k_hists[0]); i++)
        run_case(test_histogram_exact, i, k_hists[i].name);
    RUN_TEST(test_histogram_too_many_bars);
    RUN_TEST(test_line_from_graph);
    for (int i = 0; i < (int)(sizeof k_draw_errors / sizeof k_draw_errors[0]); i++) {
        snprintf(name, sizeof name, "DRAW error %d: %s", i, k_draw_errors[i].keys);
        run_case(test_draw_errors, i, name);
    }
    RUN_TEST(test_draw_range_error);
    RUN_TEST(test_program_draw_error);
    return UNITY_END();
}
