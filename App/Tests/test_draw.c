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
#include "graph.h"
#include "graph_coord.h"
#include "ui_stat.h"

#define WHITE 0xFFFFu

/* Standard window, no functions, no drawings, home screen. */
static void setup(void)
{
    UiTest_Start();
    Graph_SetParamMode(false);
    Graph_SetWindow(-10, 10, -10, 10, 1, 1, 1);
    for (uint8_t i = 0; i < GRAPH_NUM_EQ; i++) {
        Graph_GetEquationBuf(i)[0] = '\0';
        Graph_SetEquationEnabled(i, true);
    }
    UiTest_Press("2nd PRGM 1");   /* ClrDraw */
}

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

/* ClrDraw erases drawings; the next GRAPH shows the graph without them (p. 5-4). */
static void test_clrdraw(void)
{
    setup();
    type_line();
    UiTest_Press("CLEAR 2nd PRGM 1 GRAPH");
    TEST_ASSERT_EQUAL_HEX16(0, at(5, 5));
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

    UiTest_Press("2nd MATRX RIGHT 2");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, at(5, -5), "the data point");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, on_curve(-5, 1), "Y1 is plotted under it");
    UiTest_Press("CLEAR GRAPH");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, at(5, -5), "still there after GRAPH");
    UiTest_Press("CLEAR 2nd PRGM 1 GRAPH");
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

void setUp(void) {}
void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_line_stays_on_graph);
    RUN_TEST(test_clrdraw);
    RUN_TEST(test_replot_erases);
    RUN_TEST(test_variables);
    RUN_TEST(test_points);
    RUN_TEST(test_point_from_graph);
    RUN_TEST(test_scatter);
    RUN_TEST(test_shade);
    RUN_TEST(test_drawf);
    return UNITY_END();
}
