/**
 * @file    test_graph_keys.c
 * @brief   The graph screen's keys, pressed on the whole calculator: the
 *          free-moving cursor (GRAPH) and TRACE (guidebook chapter 3).
 */

#include "unity.h"
#include <string.h>
#include "ui_test.h"
#include "graph.h"
#include "graph_ui_range.h"
#include "graph_probe.h"

#define STEP_X (20.0 / (GRAPH_W - 1))   /* one dot in the standard window */
#define MID_C  (GRAPH_W / 2)             /* the middle dot */
#define MID_R  (GRAPH_H / 2)

/* Standard window, Y1=X and Y3=X^2 in function mode, home screen. */
static void setup(void)
{
    GraphProbe_Reset();
    GraphProbe_SetY(0, "X");
    GraphProbe_SetY(2, "X^2");
}

static double f_x(double x) { return x; }
static double f_sq(double x) { return x * x; }

static double cx(void) { return Graph_GetFreeCursorState()->x_math; }
static double cy(void) { return Graph_GetFreeCursorState()->y_math; }
static double tx(void) { return Graph_GetTraceState()->x; }

/* GRAPH: the cursor starts in the centre and moves a pixel per arrow key,
 * stopping at the edges of the screen (p. 3-8). */
static void test_free_cursor(void)
{
    setup();
    UiTest_Press("GRAPH");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_FREE_CURSOR, UiTest_Mode());
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, GraphProbe_X(MID_C), cx());   /* the middle dot */
    UiTest_Press("RIGHT RIGHT UP");                                /* dot to dot */
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, GraphProbe_X(MID_C + 2), cx());
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, GraphProbe_Y(MID_R - 1), cy());
    UiTest_Press("LEFT DOWN DOWN");
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, GraphProbe_X(MID_C + 1), cx());
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, GraphProbe_Y(MID_R + 1), cy());

    Graph_SetFreeCursorPos(10.0, 10.0);           /* at the top-right corner */
    UiTest_Press("RIGHT UP");
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 10.0, cx());
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 10.0, cy());

    UiTest_Press("CLEAR");                         /* any other key leaves the graph */
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
}

/* GRAPH and ENTER show the graph without the cursor or its coordinates;
 * the next arrow key brings the cursor back from the middle after GRAPH,
 * from where it was after ENTER (p. 3-9). */
static void test_free_cursor_hidden(void)
{
    setup();
    UiTest_Press("GRAPH");
    TEST_ASSERT_EQUAL_STRING("", Graph_ReadoutText(GRAPH_READOUT_X));
    TEST_ASSERT_EQUAL_STRING("", Graph_ReadoutText(GRAPH_READOUT_Y));
    UiTest_Press("RIGHT RIGHT");
    GraphProbe_AssertReadout(GRAPH_READOUT_X, "X", GraphProbe_X(MID_C + 2));
    GraphProbe_AssertReadout(GRAPH_READOUT_Y, "Y", GraphProbe_Y(MID_R));

    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_GRAPH_FREE_CURSOR, UiTest_Mode(), "ENTER stays on the graph");
    TEST_ASSERT_EQUAL_STRING("", Graph_ReadoutText(GRAPH_READOUT_X));
    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_x);
    GraphProbe_ExpectFunction(2, f_sq);
    GraphProbe_VerifyScreen("after ENTER: the graph alone");
    UiTest_Press("RIGHT");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, GraphProbe_X(MID_C + 3), cx(), "after ENTER: from where it was");

    UiTest_Press("GRAPH");
    GraphProbe_VerifyScreen("after GRAPH: the graph alone");
    UiTest_Press("RIGHT");
    TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, GraphProbe_X(MID_C + 1), cx(), "after GRAPH: from the middle");
}

/* TRACE: LEFT/RIGHT step along the function, UP/DOWN change function
 * (skipping empty ones, wrapping), past the edge the window pans by half
 * the screen, 160 dots (p. 3-10). test_graph_explore checks the points. */
static void test_trace(void)
{
    setup();
    UiTest_Press("TRACE");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_TRACE, UiTest_Mode());
    TEST_ASSERT_EQUAL_INT(0, Graph_GetTraceState()->eq_idx);
    double x0 = tx();
    UiTest_Press("RIGHT RIGHT LEFT");
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, x0 + STEP_X, tx());

    UiTest_Press("DOWN");                          /* Y1 -> Y3 (Y2 is empty) */
    TEST_ASSERT_EQUAL_INT(2, Graph_GetTraceState()->eq_idx);
    UiTest_Press("DOWN");                          /* wraps to Y1 */
    TEST_ASSERT_EQUAL_INT(0, Graph_GetTraceState()->eq_idx);
    UiTest_Press("UP");                            /* backwards to Y3 */
    TEST_ASSERT_EQUAL_INT(2, Graph_GetTraceState()->eq_idx);

    Graph_SetTraceX(10.0);                         /* at the right edge */
    UiTest_Press("RIGHT");
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, -10.0 + 160 * STEP_X, Graph_GetState()->x_min);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 10.0 + 160 * STEP_X, Graph_GetState()->x_max);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 10.0 + STEP_X, tx());
    Graph_SetTraceX(Graph_GetState()->x_min);      /* at the left edge */
    UiTest_Press("LEFT");
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, -10.0, Graph_GetState()->x_min);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, -10.0 + 159 * STEP_X, tx());

    UiTest_Press("TRACE");                         /* back to the middle point */
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, GraphProbe_X(MID_C), tx());
    UiTest_Press("GRAPH");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_FREE_CURSOR, UiTest_Mode());
    UiTest_Press("TRACE");                         /* GRAPH -> TRACE: Y1, the middle (p. 3-10) */
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_TRACE, UiTest_Mode());
    TEST_ASSERT_EQUAL_INT(0, Graph_GetTraceState()->eq_idx);
    UiTest_Press("RANGE");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_RANGE, UiTest_Mode());
}

/* ZOOM Box and Zoom In: a pixel cursor, moved by the arrows inside the
 * screen (p. 3-14). */
static void test_zoom_cursors(void)
{
    setup();
    UiTest_Press("GRAPH ZOOM 1");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_ZBOX, UiTest_Mode());
    int32_t px = Graph_GetZBoxState()->px, py = Graph_GetZBoxState()->py;
    UiTest_Press("RIGHT RIGHT DOWN");
    TEST_ASSERT_EQUAL_INT(px + 2, Graph_GetZBoxState()->px);
    TEST_ASSERT_EQUAL_INT(py + 1, Graph_GetZBoxState()->py);
    Graph_SetZBoxCursorPos(0, 0);
    UiTest_Press("LEFT UP");
    TEST_ASSERT_EQUAL_INT(0, Graph_GetZBoxState()->px);
    TEST_ASSERT_EQUAL_INT(0, Graph_GetZBoxState()->py);

    setup();
    UiTest_Press("GRAPH ZOOM 2");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_ZOOM_CURSOR, UiTest_Mode());
    Graph_SetZBoxCursorPos(GRAPH_W - 1, GRAPH_H - 1);
    UiTest_Press("RIGHT DOWN LEFT UP");
    TEST_ASSERT_EQUAL_INT(GRAPH_W - 2, Graph_GetZBoxState()->px);
    TEST_ASSERT_EQUAL_INT(GRAPH_H - 2, Graph_GetZBoxState()->py);
}

/* RANGE (p. 3-6): each value is edited in place; ENTER or DOWN keeps it
 * and moves down, UP moves up; CLEAR empties the field, and on an empty
 * field leaves; GRAPH with Xmin >= Xmax is ERROR 11. */
static void test_range_editor(void)
{
    setup();
    UiTest_Press("RANGE");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_RANGE, UiTest_Mode());
    UiTest_Press("CLEAR (-) 5 ENTER");            /* Xmin = -5 */
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, -5.0, Graph_GetState()->x_min);
    UiTest_Press("CLEAR 4 . 5 DOWN");              /* Xmax = 4.5 */
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 4.5, Graph_GetState()->x_max);
    UiTest_Press("UP UP CLEAR 9 UP");              /* UP keeps it too: Xmin = 9 */
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 9.0, Graph_GetState()->x_min);
    UiTest_Press("DOWN DOWN CLEAR (-) 2 ENTER");   /* a negative Xscl is refused */
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 1.0, Graph_GetState()->x_scl);
    UiTest_Press("UP CLEAR 0 ENTER");              /* Xscl 0: no tick marks (p. 3-6) */
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.0, Graph_GetState()->x_scl);
    UiTest_Press("GRAPH");                         /* Xmin 9 >= Xmax 4.5 */
    TEST_ASSERT_EQUAL_INT(MODE_ERROR_SCREEN, UiTest_Mode());

    setup();                                       /* Yscl 0 on the graph: X ticks only */
    UiTest_Press("RANGE DOWN DOWN DOWN DOWN DOWN CLEAR 0 GRAPH");
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.0, Graph_GetState()->y_scl);
    GraphProbe_Begin();
    GraphProbe_ExpectFunction(0, f_x);
    GraphProbe_ExpectFunction(2, f_sq);
    GraphProbe_Verify("Yscl 0: no Y tick marks");

    setup();
    UiTest_Press("RANGE CLEAR CLEAR");             /* empty the field, then leave */
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, -10.0, Graph_GetState()->x_min);
}

/* RANGE (p. 3-6): typing on a value clears it first, however long it
 * was; a value moved over is kept as it is, not rounded to the digits on
 * the screen (Trig's 2π, p. 3-16). */
static void test_range_typing_replaces(void)
{
    setup();
    UiTest_Press("RANGE 5 ENTER 2 0 ENTER");       /* over -10 and 10 */
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 5.0, Graph_GetState()->x_min);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 20.0, Graph_GetState()->x_max);
    UiTest_Press("UP UP (-) 3 ENTER");             /* (-) starts a new value too */
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, -3.0, Graph_GetState()->x_min);

    setup();
    UiTest_Press("ZOOM 7 RANGE ENTER ENTER ENTER ENTER ENTER ENTER UP GRAPH");
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, -2 * 3.14159265358979323846, Graph_GetState()->x_min);
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, 2 * 3.14159265358979323846, Graph_GetState()->x_max);
    TEST_ASSERT_DOUBLE_WITHIN(1e-13, 3.14159265358979323846 / 2, Graph_GetState()->x_scl);
}

/* ZOOM 4:Set Factors (p. 3-16): XFact and YFact, each at least 1. */
static void test_zoom_factors(void)
{
    setup();
    ZoomFactors_Set(4.0, 4.0);
    UiTest_Press("ZOOM 4");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_ZOOM_FACTORS, UiTest_Mode());
    UiTest_Press("CLEAR 2 ENTER CLEAR 3 ENTER");
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 2.0, ZoomFactors_GetX());
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 3.0, ZoomFactors_GetY());
    UiTest_Press("UP CLEAR . 5 DOWN");             /* below 1: refused */
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 2.0, ZoomFactors_GetX());
    UiTest_Press("CLEAR CLEAR");                   /* empty field, then back to ZOOM */
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_ZOOM, UiTest_Mode());

    UiTest_Press("4 RANGE");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_RANGE, UiTest_Mode());
    ZoomFactors_Set(4.0, 4.0);

    setup();                                       /* Y= opens the parametric Y= in Param mode */
    Graph_SetParamMode(true);
    UiTest_Press("ZOOM 4 Y=");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_PARAM_YEQ, UiTest_Mode());
    Graph_SetParamMode(false);
}

/* The X= readout is drawn at full brightness all along: an empty
 * half-transparent label (the parametric T=) once dimmed its fifth
 * character in function mode. */
static void test_trace_readout_not_dimmed(void)
{
    setup();
    UiTest_Press("TRACE RIGHT RIGHT RIGHT RIGHT RIGHT RIGHT RIGHT RIGHT");   /* "X=0.5016" */
    int brightest = 0;
    for (int y = GRAPH_H - 22; y < GRAPH_H; y++)
        for (int x = 83; x <= 86; x++) {                 /* the '1' of 0.5016 */
            int green = (UiTest_Pixel(x, y) >> 5) & 0x3F;
            if (green > brightest) brightest = green;
        }
    for (int y = GRAPH_H - 22; y < GRAPH_H; y += 2) {
        for (int x = 0; x < 120; x++) {
            int g = (UiTest_Pixel(x, y) >> 5) & 0x3F;
            putchar(g > 45 ? '#' : g > 20 ? '+'
                               : g > 3    ? '.'
                                          : ' ');
        }
        putchar('\n');
    }
    TEST_ASSERT_GREATER_THAN_INT_MESSAGE(50, brightest, "X= readout dimmed under the T= label");
}

void setUp(void) {}
void tearDown(void) {}

/* Entering or editing a function selects it; clearing it unselects it
 * (p. 3-4). A parametric pair is selected when either part is edited
 * (p. 4-3). */
static void test_edit_selects(void)
{
    GraphProbe_Reset();
    const GraphState_t *gs = Graph_GetState();
    UiTest_Press("Y= DOWN 2 X|T");                  /* Y2=2X, entered */
    TEST_ASSERT_TRUE_MESSAGE(gs->enabled[1], "entering Y2 selects it");
    UiTest_Press("LEFT LEFT LEFT ENTER");             /* on the = sign: unselect */
    TEST_ASSERT_FALSE(gs->enabled[1]);
    UiTest_Press("RIGHT RIGHT DEL");                  /* edit: one character of 2X gone */
    TEST_ASSERT_TRUE_MESSAGE(gs->enabled[1], "editing Y2 selects it");
    UiTest_Press("CLEAR");
    TEST_ASSERT_FALSE_MESSAGE(gs->enabled[1], "clearing Y2 unselects it");

    GraphProbe_Reset();
    Graph_SetParamMode(true);
    UiTest_Press("Y= DOWN DOWN X|T");                 /* X2T=T */
    TEST_ASSERT_TRUE_MESSAGE(gs->param_enabled[1], "editing X2T selects the pair");
    UiTest_Press("CLEAR");
    TEST_ASSERT_FALSE_MESSAGE(gs->param_enabled[1], "both parts empty: unselected");
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_free_cursor);
    RUN_TEST(test_free_cursor_hidden);
    RUN_TEST(test_trace);
    RUN_TEST(test_trace_readout_not_dimmed);
    RUN_TEST(test_zoom_cursors);
    RUN_TEST(test_range_editor);
    RUN_TEST(test_range_typing_replaces);
    RUN_TEST(test_zoom_factors);
    RUN_TEST(test_edit_selects);
    return UNITY_END();
}
