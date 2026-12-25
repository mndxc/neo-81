/**
 * @file    test_param_screens.c
 * @brief   Guidebook chapter 4 key by key on the whole calculator: the
 *          parametric Y= screen (p. 4-2), selecting a pair (p. 4-3), the
 *          RANGE screen in Param mode (p. 4-3), ZOOM Standard's T values
 *          (p. 4-5), and the examples typed as the book types them (p. 4-6
 *          to 4-8). How the curves are drawn and traced is test_graph_plot's
 *          and test_graph_explore's.
 */

#include "unity.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "ui_test.h"
#include "calc_state.h"
#include "graph.h"
#include "ui_palette.h"
#include "lvgl.h"

#define SUB1   "\xE2\x82\x81"
#define SUB2   "\xE2\x82\x82"
#define SQUARE "\xC2\xB2"
#define CUBE   "\xC2\xB3"

void setUp(void) {}
void tearDown(void) {}

/* A fresh calculator in Param mode (MODE, the fourth row, p. 1-16). */
static void start(void)
{
    UiTest_Start();
    UiTest_Press("MODE DOWN DOWN DOWN RIGHT ENTER 2nd CLEAR");
    TEST_ASSERT_TRUE_MESSAGE(Graph_GetState()->param_mode, "MODE selects Param");
}

/* Y=, the cursor on X₁t: the screen keeps the row it was last on. */
#define YEQ "Y= UP UP UP UP UP "

static bool screen_has(const char *text) { return strstr(UiTest_ScreenText(), text) != NULL; }

static void assert_screen_has(const char *text, const char *what)
{
    char msg[160];
    snprintf(msg, sizeof msg, "%s: \"%s\" on the screen", what, text);
    TEST_ASSERT_TRUE_MESSAGE(screen_has(text), msg);
}

static const char *px(int pair) { return Graph_GetState()->param_x[pair]; }
static const char *py(int pair) { return Graph_GetState()->param_y[pair]; }
static bool        selected(int pair) { return Graph_GetState()->param_enabled[pair]; }

static uint16_t rgb565(uint32_t rgb)
{
    uint32_t r = (rgb >> 16) & 0xFFu, g = (rgb >> 8) & 0xFFu, b = rgb & 0xFFu;
    return (uint16_t)(((r & 0xF8u) << 8) | ((g & 0xFCu) << 3) | (b >> 3));
}

/* The = sign of row @p row (0 = X₁t) is drawn in @p color: some pixel of it
 * is, in the box the label sits in on an otherwise empty screen. */
static bool equal_sign_is(int row, uint32_t color)
{
    uint16_t c = rgb565(color);
    for (int y = 4 + row * 28; y < 4 + row * 28 + 26; y++)
        for (int x = 44; x < 57; x++)
            if (UiTest_Pixel(x, y) == c) return true;
    return false;
}

/* ---- The Y= screen (p. 4-2) ------------------------------------------------------ */

/* In Param mode Y= shows the three pairs, X₁t … Y₃t; Y= again leaves. */
static void test_screen(void)
{
    start();
    UiTest_Press("Y=");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_PARAM_YEQ, UiTest_Mode());
    static const char *const rows[] = {"X" SUB1 "t", "Y" SUB1 "t", "X" SUB2 "t", "Y" SUB2 "t",
                                       "X\xE2\x82\x83t", "Y\xE2\x82\x83t"};
    for (int i = 0; i < 6; i++)
        assert_screen_has(rows[i], "the parametric Y= screen");
    UiTest_Press("Y=");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
}

/* X|T types T; DOWN goes from X to Y and on to the next pair, UP back; the
 * keys edit as on the function Y= screen (p. 3-5). */
static void test_entering(void)
{
    start();
    UiTest_Press(YEQ "2 X|T DOWN X|T x^2");
    UiTest_Press("DOWN 3 DOWN 4 UP UP 5");   /* to X₂t, Y₂t, back to Y₁t */
    TEST_ASSERT_EQUAL_STRING("2T", px(0));
    TEST_ASSERT_EQUAL_STRING("T" SQUARE "5", py(0));
    TEST_ASSERT_EQUAL_STRING("3", px(1));
    TEST_ASSERT_EQUAL_STRING("4", py(1));
    UiTest_Press("CLEAR 7 LEFT DEL");        /* CLEAR empties the line */
    TEST_ASSERT_EQUAL_STRING("", py(0));
    UiTest_Press("8 LEFT INS 9");
    TEST_ASSERT_EQUAL_STRING("98", py(0));
}

/* ---- Selecting (p. 4-3) ---------------------------------------------------------- */

/* Entering a component selects its pair, and the = sign of both components
 * is highlighted; ENTER on the = sign of either component changes both. */
static void test_selecting(void)
{
    start();
    UiTest_Press(YEQ);
    TEST_ASSERT_FALSE(selected(0));
    TEST_ASSERT_TRUE_MESSAGE(equal_sign_is(0, COLOR_GREY_INACTIVE), "X1t =, unselected");
    UiTest_Press("X|T DOWN X|T");
    TEST_ASSERT_TRUE(selected(0));
    TEST_ASSERT_TRUE_MESSAGE(equal_sign_is(0, COLOR_AMBER), "X1t =, selected");
    TEST_ASSERT_TRUE_MESSAGE(equal_sign_is(1, COLOR_AMBER), "Y1t =, selected");
    TEST_ASSERT_TRUE_MESSAGE(equal_sign_is(2, COLOR_GREY_INACTIVE), "X2t =, still unselected");

    UiTest_Press("LEFT LEFT ENTER");          /* Y₁t's = sign (the cursor covers it) */
    TEST_ASSERT_FALSE(selected(0));
    TEST_ASSERT_TRUE_MESSAGE(equal_sign_is(0, COLOR_GREY_INACTIVE), "X1t =, unselected from Y1t");
    UiTest_Press("UP ENTER");                 /* X₁t's = sign */
    TEST_ASSERT_TRUE(selected(0));
    TEST_ASSERT_TRUE_MESSAGE(equal_sign_is(1, COLOR_AMBER), "Y1t =, selected from X1t");

    UiTest_Press("RIGHT CLEAR DOWN CLEAR");   /* both cleared: unselected (p. 3-4) */
    TEST_ASSERT_FALSE(selected(0));
}

/* ---- Menus on the parametric Y= screen (p. 4-2: as on p. 3-4) ----------------------- */

/* MATH, TEST, VARS and Y-VARS copy to the component being edited and come
 * back to the screen; CLEAR in a menu comes back without copying. The
 * inverse of p. 9-10 is entered this way: X₂t=Y₁t, Y₂t=X₁t. */
static void test_menus(void)
{
    start();
    UiTest_Press(YEQ "X|T MATH 3");   /* ³ */
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_GRAPH_PARAM_YEQ, UiTest_Mode(), "back from MATH");
    TEST_ASSERT_EQUAL_STRING("T" CUBE, px(0));
    UiTest_Press("2nd MATH 5 0");   /* TEST <, then 0 */
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_GRAPH_PARAM_YEQ, UiTest_Mode(), "back from TEST");
    TEST_ASSERT_EQUAL_STRING("T" CUBE "<0", px(0));
    UiTest_Press("DOWN VARS LEFT 1");   /* RNG Xmin */
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_GRAPH_PARAM_YEQ, UiTest_Mode(), "back from VARS");
    TEST_ASSERT_EQUAL_STRING("Xmin", py(0));
    UiTest_Press("MATH CLEAR");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_GRAPH_PARAM_YEQ, UiTest_Mode(), "CLEAR in MATH");
    TEST_ASSERT_EQUAL_STRING("Xmin", py(0));

    UiTest_Press("DOWN 2nd VARS 6");   /* X₂t=Y₁t */
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_GRAPH_PARAM_YEQ, UiTest_Mode(), "back from Y-VARS");
    UiTest_Press("DOWN 2nd VARS 5");   /* Y₂t=X₁t */
    TEST_ASSERT_EQUAL_STRING("Y" SUB1 "t", px(1));
    TEST_ASSERT_EQUAL_STRING("X" SUB1 "t", py(1));
    TEST_ASSERT_TRUE(selected(1));
}

/* ---- RANGE in Param mode (p. 4-3) and ZOOM Standard (p. 4-5) ------------------------- */

/* Tmin, Tmax and Tstep, not Xres; the defaults in Radian mode, Tmax and
 * Tstep shown as numbers. */
static void test_range(void)
{
    start();
    UiTest_Press("RANGE");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_RANGE, UiTest_Mode());
    assert_screen_has("Tmin=0", "RANGE");
    assert_screen_has("Tmax=6.283185307", "RANGE");
    assert_screen_has("Tstep=.104719755", "RANGE");
    assert_screen_has("Yscl=1", "RANGE");
    TEST_ASSERT_NULL_MESSAGE(strstr(UiTest_ScreenText(), "Xres"), "no Xres in Param mode");
}

/* ZOOM changes only X and Y, except Standard, which also sets the T values. */
static void test_zoom_and_t(void)
{
    start();
    UiTest_Press("RANGE 1 ENTER 3 ENTER . 5 ENTER");   /* Tmin 1, Tmax 3, Tstep .5 */
    UiTest_Press(YEQ "X|T DOWN X|T ZOOM 3 ENTER");     /* Zoom Out at the centre */
    const GraphState_t *gs = Graph_GetState();
    TEST_ASSERT_EQUAL_DOUBLE(1, gs->t_min);
    TEST_ASSERT_EQUAL_DOUBLE(3, gs->t_max);
    TEST_ASSERT_EQUAL_DOUBLE(.5, gs->t_step);
    TEST_ASSERT_TRUE_MESSAGE(gs->x_min < -39, "Zoom Out widened X");
    UiTest_Press("ZOOM 6");                           /* Standard */
    TEST_ASSERT_EQUAL_DOUBLE(0, gs->t_min);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, 2 * M_PI, gs->t_max);
    TEST_ASSERT_DOUBLE_WITHIN(1e-12, M_PI / 30, gs->t_step);
    TEST_ASSERT_EQUAL_DOUBLE(-10, gs->x_min);
}

/* ---- The examples, typed (p. 4-6 to 4-8) ----------------------------------------------- */

/* The kicked ball (p. 4-6), in Degree mode: TRACE starts at the middle T
 * and shows X, Y and T. */
static void test_simulating_motion(void)
{
    start();
    UiTest_Press("MODE DOWN DOWN RIGHT ENTER 2nd CLEAR");   /* Deg */
    UiTest_Press(YEQ "4 0 X|T COS 6 0 DOWN 4 0 X|T SIN 6 0 - 1 6 X|T x^2");
    TEST_ASSERT_EQUAL_STRING("40Tcos 60", px(0));
    TEST_ASSERT_EQUAL_STRING("40Tsin 60-16T" SQUARE, py(0));
    UiTest_Press("RANGE 0 ENTER 2 . 5 ENTER . 0 2 ENTER");
    UiTest_Press("(-) 5 ENTER 5 0 ENTER 5 ENTER (-) 5 ENTER 2 0 ENTER 5 ENTER");
    UiTest_Press("GRAPH TRACE");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_TRACE, UiTest_Mode());
    assert_screen_has("T=1.26", "TRACE starts at the middle T, 1.25, on a Tstep");
    assert_screen_has("X=25.2", "X at T 1.26");
    assert_screen_has("Y=18.2461", "Y at T 1.26");
    UiTest_Press("RIGHT");
    assert_screen_has("T=1.28", "RIGHT, one Tstep");
}

/* The spiral (p. 4-7): Tmax changed on the RANGE screen to 25. */
static void test_spiral(void)
{
    start();
    UiTest_Press(YEQ ". 5 X|T COS X|T DOWN . 5 X|T SIN X|T ZOOM 6");
    TEST_ASSERT_EQUAL_STRING(".5Tcos T", px(0));
    TEST_ASSERT_EQUAL_STRING(".5Tsin T", py(0));
    UiTest_Press("RANGE DOWN 2 5 ENTER GRAPH");
    TEST_ASSERT_EQUAL_DOUBLE(25, Graph_GetState()->t_max);
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_FREE_CURSOR, UiTest_Mode());
    /* X, Y and T are left at the last point plotted (p. 4-4) */
    double t = CalcState_Get()->vars['T' - 'A'];
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, .5 * t * cos(t), CalcState_Get()->vars['X' - 'A']);
}

/* The rose (p. 4-8), typed as the book prints it: 11 sin 4 T cos T is
 * 11·sin(4T)·cos(T). */
static void test_rose(void)
{
    start();
    UiTest_Press(YEQ "1 1 SIN 4 X|T COS X|T DOWN 1 1 SIN 4 X|T SIN X|T ZOOM 6 TRACE");
    TEST_ASSERT_EQUAL_STRING("11sin 4Tcos T", px(0));
    double t = M_PI;   /* the middle T of 0 … 2π */
    assert_screen_has("T=3.1416", "TRACE at the middle T");
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 11 * sin(4 * t) * cos(t), CalcState_Get()->vars['X' - 'A']);
    UiTest_Press("RIGHT");
    t = M_PI + M_PI / 30;
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 11 * sin(4 * t) * cos(t), CalcState_Get()->vars['X' - 'A']);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 11 * sin(4 * t) * sin(t), CalcState_Get()->vars['Y' - 'A']);
}

/* The visible label that starts with @p start, or NULL. */
static lv_obj_t *label_starting(lv_obj_t *obj, const char *start)
{
    if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN)) return NULL;
    if (lv_obj_check_type(obj, &lv_label_class) && strncmp(lv_label_get_text(obj), start, strlen(start)) == 0) return obj;
    for (uint32_t i = 0; i < lv_obj_get_child_count(obj); i++) {
        lv_obj_t *found = label_starting(lv_obj_get_child(obj, (int32_t)i), start);
        if (found != NULL) return found;
    }
    return NULL;
}

/* X, Y and T can all be read (p. 4-6), long values too: none covers another. */
static void test_trace_readouts_dont_overlap(void)
{
    start();
    UiTest_Press(YEQ "5 COS X|T DOWN 5 SIN X|T GRAPH TRACE RIGHT RIGHT RIGHT");
    static const char *const name[3] = {"X=", "Y=", "T="};
    lv_area_t                at[3];
    for (int i = 0; i < 3; i++) {
        lv_obj_t *lbl = label_starting(lv_screen_active(), name[i]);
        TEST_ASSERT_NOT_NULL_MESSAGE(lbl, name[i]);
        lv_obj_get_coords(lbl, &at[i]);
        TEST_ASSERT_TRUE_MESSAGE(at[i].x1 >= 0 && at[i].x2 < 320, name[i]);
    }
    for (int i = 0; i < 3; i++) {
        const lv_area_t *a = &at[i], *b = &at[(i + 1) % 3];
        bool             apart = a->x2 < b->x1 || b->x2 < a->x1 || a->y2 < b->y1 || b->y2 < a->y1;
        TEST_ASSERT_TRUE_MESSAGE(apart, name[i]);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_screen);
    RUN_TEST(test_entering);
    RUN_TEST(test_selecting);
    RUN_TEST(test_menus);
    RUN_TEST(test_range);
    RUN_TEST(test_zoom_and_t);
    RUN_TEST(test_simulating_motion);
    RUN_TEST(test_spiral);
    RUN_TEST(test_rose);
    RUN_TEST(test_trace_readouts_dont_overlap);
    return UNITY_END();
}
