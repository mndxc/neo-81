/**
 * @file    test_graph_exits.c
 * @brief   Leaving the graph's cursor screens, pressed on the whole
 *          calculator: ZOOM Box after its first corner (p. 3-12), the Zoom
 *          In/Out cursor (p. 3-13), the DRAW cursor of Line( and the PT
 *          instructions (p. 5-5, 5-6), and the Y= screen (p. 3-5). The
 *          guidebook's rule for each: another screen's key goes to that
 *          screen, 2nd QUIT to the Home screen, and nothing is changed by
 *          leaving. What the zooms and drawings do is test_graph_zoom's and
 *          test_draw's.
 */

#include "unity.h"
#include <stdio.h>
#include <string.h>

#include "graph_probe.h"
#include "graph_ui_range.h"
#include "ui_test.h"
#include "expr_editor.h"

#define WHITE 0xFFFFu

static const GraphState_t *gs(void) { return Graph_GetState(); }

/* Y1 = X, in -3..7 by -1..2, on the Home screen. */
static void setup(void)
{
    GraphProbe_Reset();
    Graph_SetWindow(-3, 7, -1, 2, 0.5, 0.2, 1);
    GraphProbe_SetY(0, "X");
}

static void press_n(const char *key, int n)
{
    for (int i = 0; i < n; i++)
        UiTest_Press(key);
}

static void assert_window_kept(const char *what)
{
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(-3, gs()->x_min, what);
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(7, gs()->x_max, what);
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(-1, gs()->y_min, what);
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(2, gs()->y_max, what);
}

/* The keys that leave a cursor screen for another screen (p. 3-12, 5-3),
 * and where each goes. */
static const struct {
    const char *key;
    CalcMode_t  to;
} leave[] = {
    {"Y=", MODE_GRAPH_YEQ},
    {"RANGE", MODE_GRAPH_RANGE},
    {"ZOOM", MODE_GRAPH_ZOOM},
    {"TRACE", MODE_GRAPH_TRACE},
    {"GRAPH", MODE_GRAPH_FREE_CURSOR},
    {"2nd CLEAR", MODE_NORMAL},
    {"CLEAR", MODE_NORMAL},
};
#define N_LEAVE (sizeof leave / sizeof leave[0])

/* ---- ZOOM Box (p. 3-12) ----------------------------------------------------- */

/* With the first corner picked, another screen's key cancels the box: the
 * RANGE is as it was, and the next Box starts without a corner. */
static void test_zbox_after_first_corner(void)
{
    for (size_t i = 0; i < N_LEAVE; i++) {
        char what[48];
        snprintf(what, sizeof what, "Box, first corner, then %s", leave[i].key);
        setup();
        UiTest_Press("ZOOM 1");
        press_n("LEFT", 20);
        UiTest_Press("UP ENTER");
        press_n("RIGHT", 40);
        UiTest_Press(leave[i].key);
        TEST_ASSERT_EQUAL_INT_MESSAGE(leave[i].to, UiTest_Mode(), what);
        assert_window_kept(what);

        UiTest_Press("2nd CLEAR ZOOM 1");
        TEST_ASSERT_FALSE_MESSAGE(Graph_GetZBoxState()->corner1_set, "the next Box starts without a corner");
        UiTest_Press("2nd CLEAR");
    }
}

/* Any other key ends the box too, back on the Home screen, where it acts as
 * after a graph drawn from there (DEVIATIONS): a digit is typed on the Home
 * line, which is on the screen. */
static void test_zbox_other_key(void)
{
    setup();
    UiTest_Press("ZOOM 1 ENTER RIGHT RIGHT 2");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    TEST_ASSERT_FALSE_MESSAGE(Graph_IsVisible(), "the Home screen is shown");
    TEST_ASSERT_EQUAL_STRING("2", ExprEditor_GetBuf());
    assert_window_kept("Box, then 2");
}

/* ---- Zoom In and Zoom Out (p. 3-13, 3-14) ----------------------------------- */

/* Before ENTER, leaving zooms nothing. */
static void test_zoom_cursor(void)
{
    for (size_t i = 0; i < N_LEAVE; i++) {
        char what[48];
        snprintf(what, sizeof what, "Zoom In, then %s", leave[i].key);
        setup();
        UiTest_Press("ZOOM 2 LEFT LEFT");
        UiTest_Press(leave[i].key);
        TEST_ASSERT_EQUAL_INT_MESSAGE(leave[i].to, UiTest_Mode(), what);
        assert_window_kept(what);
        UiTest_Press("2nd CLEAR");
    }
    setup();
    UiTest_Press("ZOOM 3 2");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), "Zoom Out, then 2");
    TEST_ASSERT_FALSE_MESSAGE(Graph_IsVisible(), "Zoom Out, then 2: the Home screen");
    TEST_ASSERT_EQUAL_STRING("2", ExprEditor_GetBuf());
    assert_window_kept("Zoom Out, then 2");
}

/* ---- The DRAW cursor (p. 5-5, 5-6) ------------------------------------------ */

/* Line( with its first point picked: leaving draws no line, and the next
 * Line( starts again from its first point. */
static void test_draw_line_leave(void)
{
    for (size_t i = 0; i < N_LEAVE; i++) {
        char what[48];
        snprintf(what, sizeof what, "Line(, first point, then %s", leave[i].key);
        setup();
        UiTest_Press("GRAPH 2nd PRGM 2");
        TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_GRAPH_DRAW_CURSOR, UiTest_Mode(), what);
        UiTest_Press("UP ENTER");
        press_n("RIGHT", 30);
        UiTest_Press(leave[i].key);
        TEST_ASSERT_EQUAL_INT_MESSAGE(leave[i].to, UiTest_Mode(), what);
        assert_window_kept(what);
        UiTest_Press("2nd CLEAR GRAPH");
        int row = GRAPH_H / 2 - 1;
        TEST_ASSERT_NOT_EQUAL_MESSAGE(WHITE, UiTest_Pixel(GRAPH_W / 2 + 15, row), "no line was drawn");
    }

    /* the next Line( has no first point: two picks draw one line from the
     * second pick, not from the abandoned one */
    setup();
    UiTest_Press("GRAPH 2nd PRGM 2 UP ENTER");
    press_n("RIGHT", 30);
    UiTest_Press("Y= GRAPH 2nd PRGM 2");
    press_n("DOWN", 10);
    UiTest_Press("ENTER");
    press_n("LEFT", 10);
    UiTest_Press("ENTER GRAPH");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, UiTest_Pixel(GRAPH_W / 2 - 5, GRAPH_H / 2 + 10), "the new line, between its picks");
    TEST_ASSERT_NOT_EQUAL_MESSAGE(WHITE, UiTest_Pixel(GRAPH_W / 2 + 15, GRAPH_H / 2 - 1), "nothing from the old first point");
}

/* DRAW in the DRAW cursor opens the DRAW menu again; any other key goes to
 * the Home screen, and a digit is typed there. */
static void test_draw_cursor_other_keys(void)
{
    setup();
    UiTest_Press("GRAPH 2nd PRGM 3 2nd PRGM");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_DRAW_MENU, UiTest_Mode(), "DRAW: the DRAW menu");
    UiTest_Press("3 2");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), "PT-On(, then 2");
    TEST_ASSERT_FALSE_MESSAGE(Graph_IsVisible(), "PT-On(, then 2: the Home screen");
    TEST_ASSERT_EQUAL_STRING("2", ExprEditor_GetBuf());
}

/* ---- The Y= screen (p. 3-5) ------------------------------------------------ */

/* "Select another screen": TRACE from Y= traces the selected function. */
static void test_yeq_trace(void)
{
    setup();
    UiTest_Press("Y= TRACE");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_GRAPH_TRACE, UiTest_Mode(), "TRACE from Y=");
    TEST_ASSERT_EQUAL_INT(0, Graph_GetTraceState()->eq_idx);
    TEST_ASSERT_TRUE(Graph_IsVisible());
}

/* ---- Runner ------------------------------------------------------------------- */

void setUp(void) {}
void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_zbox_after_first_corner);
    RUN_TEST(test_zbox_other_key);
    RUN_TEST(test_zoom_cursor);
    RUN_TEST(test_draw_line_leave);
    RUN_TEST(test_draw_cursor_other_keys);
    RUN_TEST(test_yeq_trace);
    return UNITY_END();
}
