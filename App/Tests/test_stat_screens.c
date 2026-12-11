/**
 * @file    test_stat_screens.c
 * @brief   Guidebook chapter 7, pressed key by key on the whole calculator:
 *          the DATA editor (p. 7-4, 7-5), both worked examples (p. 7-17,
 *          7-18), storing to a data point (p. 7-16) and the plots (p. 7-15).
 *
 * The instructions themselves, their errors and results text are in
 * test_instructions.c; the arithmetic in test_stat.c.
 */

#include "unity.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui_test.h"
#include "graph.h"
#include "graph_probe.h"
#include "ui_stat.h"
#include "ui_error.h"

#define WHITE 0xFFFFu

static const StatData_t *data(void) { return Stat_GetData(); }

static void set_points(int n, const double *x, const double *y)
{
    StatData_t d = {0};
    for (int i = 0; i < n; i++) {
        d.list_x[i] = x[i];
        d.list_y[i] = y[i];
    }
    d.list_len = (uint8_t)n;
    Stat_SetData(&d);
}

/* A fresh calculator, the data cleared with ClrStat (p. 7-3). */
static void start(void)
{
    UiTest_Start();
    GraphProbe_Reset();
    UiTest_Press("2nd MATRX LEFT 2 ENTER CLEAR");
    TEST_ASSERT_EQUAL_UINT8(0, data()->list_len);
}

/* Type a number key by key ("150000"). */
static void type_number(const char *digits)
{
    char key[2] = {0};
    for (const char *p = digits; *p; p++) {
        key[0] = *p;
        UiTest_Press(key);
    }
}

/* <Edit> from STAT DATA (p. 7-4). */
static void open_editor(void)
{
    UiTest_Press("2nd MATRX LEFT 1");
    TEST_ASSERT_EQUAL_INT(MODE_STAT_EDIT, UiTest_Mode());
}

/* ---- Entering and editing data (p. 7-4, 7-5) -------------------------------- */

/* X, ENTER, Y, ENTER, next X; ENTER alone on Y keeps the default 1 (p. 7-4). */
static void test_entering_data(void)
{
    start();
    open_editor();
    UiTest_Press("7 6 ENTER ENTER 8 9 ENTER 2 ENTER");
    TEST_ASSERT_EQUAL_UINT8(2, data()->list_len);
    TEST_ASSERT_EQUAL_DOUBLE(76, data()->list_x[0]);
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(1, data()->list_y[0], "ENTER keeps the default frequency 1");
    TEST_ASSERT_EQUAL_DOUBLE(89, data()->list_x[1]);
    TEST_ASSERT_EQUAL_DOUBLE(2, data()->list_y[1]);
}

/* Typing on a value replaces it: "the original value is cleared
 * automatically when you begin typing" (p. 7-5). */
static void test_typing_replaces_a_value(void)
{
    start();
    const double x[2] = {5, 6}, y[2] = {3, 4};
    set_points(2, x, y);
    open_editor();
    UiTest_Press("7 ENTER 8 ENTER");
    TEST_ASSERT_EQUAL_DOUBLE(7, data()->list_x[0]);
    TEST_ASSERT_EQUAL_DOUBLE(8, data()->list_y[0]);
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(6, data()->list_x[1], "the next point is untouched");
}

/* UP on the first point goes to the empty point after the last (p. 7-5). */
static void test_up_goes_to_the_end(void)
{
    start();
    const double x[3] = {1, 2, 3}, y[3] = {1, 1, 1};
    set_points(3, x, y);
    open_editor();
    UiTest_Press("UP 9 ENTER 4 ENTER");
    TEST_ASSERT_EQUAL_UINT8(4, data()->list_len);
    TEST_ASSERT_EQUAL_DOUBLE(9, data()->list_x[3]);
    TEST_ASSERT_EQUAL_DOUBLE(4, data()->list_y[3]);
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(1, data()->list_x[0], "the first point is untouched");
}

/* LEFT onto the = sign of an X value, then INS makes a point before it with
 * the cursor on its X; LEFT then DEL deletes a point (p. 7-5). */
static void test_insert_and_delete_a_point(void)
{
    start();
    const double x[3] = {1, 2, 3}, y[3] = {10, 20, 30};
    set_points(3, x, y);
    open_editor();
    UiTest_Press("ENTER ENTER LEFT INS 8 ENTER 4 ENTER");   /* before point 2 */
    TEST_ASSERT_EQUAL_UINT8(4, data()->list_len);
    TEST_ASSERT_EQUAL_DOUBLE(8, data()->list_x[1]);
    TEST_ASSERT_EQUAL_DOUBLE(4, data()->list_y[1]);
    TEST_ASSERT_EQUAL_DOUBLE(2, data()->list_x[2]);

    UiTest_Press("LEFT DEL");   /* the cursor is on point 3's X: (2, 20) goes */
    TEST_ASSERT_EQUAL_UINT8(3, data()->list_len);
    TEST_ASSERT_EQUAL_DOUBLE(8, data()->list_x[1]);
    TEST_ASSERT_EQUAL_DOUBLE(3, data()->list_x[2]);
}

/* RIGHT and LEFT put the cursor over a digit of a stored value, which is
 * then typed over or deleted with DEL (p. 7-5). The cursor starts on the
 * first digit. */
static void test_cursor_over_digits(void)
{
    start();
    const double x[1] = {123}, y[1] = {45};
    set_points(1, x, y);
    open_editor();
    UiTest_Press("RIGHT 9 ENTER");
    TEST_ASSERT_EQUAL_DOUBLE(193, data()->list_x[0]);
    UiTest_Press("RIGHT DEL ENTER");
    TEST_ASSERT_EQUAL_DOUBLE(4, data()->list_y[0]);
    UiTest_Press("UP UP RIGHT RIGHT LEFT DEL ENTER");   /* back on X: 193 -> 13 */
    TEST_ASSERT_EQUAL_DOUBLE(13, data()->list_x[0]);
}

/* LEFT from a Y value lands on its = sign, where DEL deletes the point and
 * INS inserts one before it (p. 7-5: "the = sign of either the X or Y data
 * value"). RIGHT from the = sign goes back to the value's first digit. */
static void test_left_onto_the_y_equal_sign(void)
{
    start();
    const double x[3] = {1, 2, 3}, y[3] = {10, 20, 30};
    set_points(3, x, y);
    open_editor();
    UiTest_Press("ENTER ENTER ENTER LEFT DEL");   /* point 2's Y */
    TEST_ASSERT_EQUAL_UINT8(2, data()->list_len);
    TEST_ASSERT_EQUAL_DOUBLE(3, data()->list_x[1]);

    UiTest_Press("INS 7 ENTER");   /* still on the = sign: before (3, 30) */
    TEST_ASSERT_EQUAL_UINT8(3, data()->list_len);
    TEST_ASSERT_EQUAL_DOUBLE(7, data()->list_x[1]);
    TEST_ASSERT_EQUAL_DOUBLE(3, data()->list_x[2]);

    UiTest_Press("ENTER ENTER LEFT RIGHT 5 ENTER");   /* point 3's Y, 30 -> 50 */
    TEST_ASSERT_EQUAL_DOUBLE(50, data()->list_y[2]);
}

/* Moving over a value with ENTER leaves it as it was, not rounded to the
 * digits on the screen. */
static void test_enter_keeps_a_value_whole(void)
{
    start();
    const double x[1] = {1.0 / 3.0}, y[1] = {2.0 / 3.0};
    set_points(1, x, y);
    open_editor();
    UiTest_Press("ENTER ENTER");
    TEST_ASSERT_EQUAL_DOUBLE(1.0 / 3.0, data()->list_x[0]);
    TEST_ASSERT_EQUAL_DOUBLE(2.0 / 3.0, data()->list_y[0]);
}

/* [2nd][QUIT] goes to the Home screen; [2nd][STAT] to the STAT menus (p. 7-4). */
static void test_leaving_the_editor(void)
{
    start();
    open_editor();
    UiTest_Press("2nd CLEAR");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    open_editor();
    UiTest_Press("2nd MATRX");
    TEST_ASSERT_EQUAL_INT(MODE_STAT_MENU, UiTest_Mode());
}

/* On the = sign the cursor stays on = signs: DOWN and UP move it to the
 * next and the previous point, where DEL deletes that point (p. 7-5); LEFT
 * does nothing more, and a digit replaces the value. */
static void test_moving_on_the_equal_sign(void)
{
    start();
    const double x[4] = {1, 2, 3, 4}, y[4] = {10, 20, 30, 40};
    set_points(4, x, y);
    open_editor();
    UiTest_Press("LEFT DOWN DEL");   /* point 2 */
    TEST_ASSERT_EQUAL_UINT8(3, data()->list_len);
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(1, data()->list_x[0], "DOWN: point 1 kept");
    TEST_ASSERT_EQUAL_DOUBLE(3, data()->list_x[1]);

    UiTest_Press("ENTER DEL");   /* ENTER as DOWN: point 3, now (4, 40) */
    TEST_ASSERT_EQUAL_UINT8(2, data()->list_len);
    TEST_ASSERT_EQUAL_DOUBLE(3, data()->list_x[1]);

    UiTest_Press("UP UP DEL");   /* point 1, and no further up */
    TEST_ASSERT_EQUAL_UINT8(1, data()->list_len);
    TEST_ASSERT_EQUAL_DOUBLE(3, data()->list_x[0]);

    UiTest_Press("LEFT 7 ENTER");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(7, data()->list_x[0], "LEFT stays; 7 replaces the value");
    TEST_ASSERT_EQUAL_UINT8(1, data()->list_len);
}

/* DEL on the last point's = sign leaves the cursor on the new last point. */
static void test_delete_the_last_point(void)
{
    start();
    const double x[3] = {1, 2, 3}, y[3] = {10, 20, 30};
    set_points(3, x, y);
    open_editor();
    UiTest_Press("UP UP LEFT DEL");   /* the empty point, then point 3's Y = */
    TEST_ASSERT_EQUAL_UINT8(2, data()->list_len);
    UiTest_Press("9 ENTER");
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(2, data()->list_len, "typed on point 2, not a new point");
    TEST_ASSERT_EQUAL_DOUBLE(2, data()->list_x[1]);
    TEST_ASSERT_EQUAL_DOUBLE(9, data()->list_y[1]);
}

/* Y typed first on the empty point makes a point whose X is blank (0), as
 * ClrStat leaves it (p. 7-3). */
static void test_y_first_on_the_empty_point(void)
{
    start();
    open_editor();
    UiTest_Press("ENTER 5 ENTER");
    TEST_ASSERT_EQUAL_UINT8(1, data()->list_len);
    TEST_ASSERT_EQUAL_DOUBLE(0, data()->list_x[0]);
    TEST_ASSERT_EQUAL_DOUBLE(5, data()->list_y[0]);
}

/* CLEAR empties the value; on an empty value, or on the = sign, it goes back
 * to the STAT menu, as on the RANGE screen. The value cleared but not
 * retyped is kept. */
static void test_clear_returns_to_the_menu(void)
{
    start();
    const double x[1] = {5}, y[1] = {3};
    set_points(1, x, y);
    open_editor();
    UiTest_Press("CLEAR");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_STAT_EDIT, UiTest_Mode(), "the first CLEAR empties the value");
    UiTest_Press("CLEAR");
    TEST_ASSERT_EQUAL_INT(MODE_STAT_MENU, UiTest_Mode());
    TEST_ASSERT_EQUAL_DOUBLE(5, data()->list_x[0]);

    UiTest_Press("1 LEFT CLEAR");   /* Edit again, onto the = sign */
    TEST_ASSERT_EQUAL_INT(MODE_STAT_MENU, UiTest_Mode());
    TEST_ASSERT_EQUAL_UINT8(1, data()->list_len);
}

/* A list longer than the screen scrolls down with the cursor and back up
 * again, the arrows on the side saying there is more. */
static void test_long_list_scrolls(void)
{
    start();
    double x[12], y[12];
    for (int i = 0; i < 12; i++)
        x[i] = i + 1, y[i] = 1;
    set_points(12, x, y);
    open_editor();
    TEST_ASSERT_NOT_NULL(strstr(UiTest_ScreenText(), "  1=1"));
    for (int i = 0; i < 11; i++)
        UiTest_Press("ENTER ENTER");   /* to point 12 */
    TEST_ASSERT_NULL_MESSAGE(strstr(UiTest_ScreenText(), "  1=1"), "scrolled down");
    TEST_ASSERT_NOT_NULL(strstr(UiTest_ScreenText(), " 12=12"));
    for (int i = 0; i < 11; i++)
        UiTest_Press("UP UP");   /* back to point 1 */
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(UiTest_ScreenText(), "  1=1"), "scrolled back up");
    TEST_ASSERT_NULL(strstr(UiTest_ScreenText(), " 12=12"));
    UiTest_Press("7 ENTER");
    TEST_ASSERT_EQUAL_DOUBLE(7, data()->list_x[0]);
}

/* ---- The worked examples (p. 7-17, 7-18) ------------------------------------ */

/* Quiz scores, 89 and 90 twice each: mean 88.1 (p. 7-17). */
static void test_one_variable_example(void)
{
    static const struct {
        const char *x, *freq;   /* freq NULL: ENTER keeps 1 */
    } k[] = {{"76", NULL}, {"89", "2"}, {"88", NULL}, {"96", NULL}, {"90", "2"}, {"94", NULL}, {"84", NULL}, {"85", NULL}};
    start();
    open_editor();
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++) {
        type_number(k[i].x);
        UiTest_Press("ENTER");
        if (k[i].freq) type_number(k[i].freq);
        UiTest_Press("ENTER");
    }
    UiTest_Press("2nd CLEAR 2nd MATRX 1");
    TEST_ASSERT_EQUAL_STRING("1-Var", UiTest_ScreenRow(0));
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_INT(MODE_STAT_RESULTS, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("x\xCC\x84=88.1\n\xCE\xA3x=881\n\xCE\xA3x\xC2\xB2=77895\n"
                             "Sx=5.566766466\n\xCF\x83x=5.281098371\nn=10",
                             Stat_GetResultsText());
}

/* Buildings against population: each model's r, PwrReg the best, and its
 * RegEQ at X = 300,000 gives 11.60611211 (p. 7-18). The TI-81's 13-digit
 * arithmetic gives a = 4.874211472E-8; double gives ...482E-8, so the last
 * digits of the prediction differ (DEVIATIONS, Number format). */
static void test_two_variable_example(void)
{
    static const char *const x[] = {"150000", "250000", "500000", "500000", "750000", "800000", "950000"};
    static const char *const y[] = {"4", "9", "31", "20", "55", "42", "73"};
    static const struct {
        const char *keys;
        double      r;
    } model[] = {{"2nd MATRX 2 ENTER", 0.9573174921},
                 {"2nd MATRX 3 ENTER", 0.8982177245},
                 {"2nd MATRX 4 ENTER", 0.9593422540},
                 {"2nd MATRX 5 ENTER", 0.9866338267}};
    start();
    open_editor();
    for (int i = 0; i < 7; i++) {
        type_number(x[i]);
        UiTest_Press("ENTER");
        type_number(y[i]);
        UiTest_Press("ENTER");
    }
    TEST_ASSERT_EQUAL_UINT8(7, data()->list_len);
    UiTest_Press("2nd CLEAR");
    for (size_t i = 0; i < 4; i++) {
        UiTest_Press(model[i].keys);
        TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_STAT_RESULTS, UiTest_Mode(), model[i].keys);
        TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, model[i].r, Stat_GetResults()->reg_r, model[i].keys);
        UiTest_Press("CLEAR");
    }
    UiTest_Press("3 0 0 0 0 0 STO X|T ENTER VARS RIGHT RIGHT 4 ENTER");   /* PwrReg ran last */
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 11.60611211, strtod(UiTest_LastResult(), NULL));
}

/* ---- Storing to a data point (p. 7-16) -------------------------------------- */

/* {x}( and {y}( store to a point, or to the one after the last, which adds
 * a point; ClrStat's Y is 1 (p. 7-3). Two past the last is an error. */
static void test_store_to_a_data_point(void)
{
    start();
    UiTest_Press("5 STO 2nd 0 1 ) ENTER");
    TEST_ASSERT_EQUAL_UINT8_MESSAGE(1, data()->list_len, "one past the last adds a point");
    TEST_ASSERT_EQUAL_DOUBLE(5, data()->list_x[0]);
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(1, data()->list_y[0], "its Y is 1");

    UiTest_Press("CLEAR 3 STO 2nd . 1 ) ENTER CLEAR 2nd 0 1 ) * 2nd . 1 ) ENTER");
    TEST_ASSERT_EQUAL_STRING("15", UiTest_LastResult());

    UiTest_Press("CLEAR 7 STO 2nd 0 3 ) ENTER");
    TEST_ASSERT_EQUAL_INT(MODE_ERROR_SCREEN, UiTest_Mode());
    UiTest_Press("2");
    TEST_ASSERT_EQUAL_UINT8(1, data()->list_len);
}

/* ---- Plots (p. 7-15) -------------------------------------------------------- */

static uint16_t at(double x, double y) { return UiTest_Pixel(Graph_MathXToPx(x), Graph_MathYToPx(y)); }

/* A value on the edge of a bar counts in the bar to its right (p. 7-15). */
static void test_hist_edge_goes_right(void)
{
    start();
    Graph_SetWindow(0, 10, 0, 10, 1, 1, 1);
    const double x[1] = {2}, f[1] = {1};
    set_points(1, x, f);
    UiTest_Press("2nd MATRX RIGHT 1 ENTER");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, at(2.5, 5), "the bar from 2 to 3");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(0, at(1.5, 5), "not the bar from 1 to 2");
}

/* xyLine joins the points in list order; Scatter doesn't (p. 7-15). */
static void test_xyline_joins_the_points(void)
{
    start();
    Graph_SetWindow(0, 10, 0, 10, 1, 1, 1);
    const double x[2] = {2, 6}, y[2] = {2, 6};
    set_points(2, x, y);
    UiTest_Press("2nd MATRX RIGHT 2 ENTER");
    TEST_ASSERT_EQUAL_HEX16(WHITE, at(2, 2));
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(0, at(4, 4), "Scatter: no line");
    UiTest_Press("CLEAR 2nd PRGM 1 ENTER CLEAR 2nd MATRX RIGHT 3 ENTER");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(WHITE, at(4, 4), "xyLine: the line");
}

void setUp(void) {}
void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_entering_data);
    RUN_TEST(test_typing_replaces_a_value);
    RUN_TEST(test_up_goes_to_the_end);
    RUN_TEST(test_insert_and_delete_a_point);
    RUN_TEST(test_cursor_over_digits);
    RUN_TEST(test_left_onto_the_y_equal_sign);
    RUN_TEST(test_enter_keeps_a_value_whole);
    RUN_TEST(test_leaving_the_editor);
    RUN_TEST(test_moving_on_the_equal_sign);
    RUN_TEST(test_delete_the_last_point);
    RUN_TEST(test_y_first_on_the_empty_point);
    RUN_TEST(test_clear_returns_to_the_menu);
    RUN_TEST(test_long_list_scrolls);
    RUN_TEST(test_one_variable_example);
    RUN_TEST(test_two_variable_example);
    RUN_TEST(test_store_to_a_data_point);
    RUN_TEST(test_hist_edge_goes_right);
    RUN_TEST(test_xyline_joins_the_points);
    return UNITY_END();
}
