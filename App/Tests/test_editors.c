/**
 * @file    test_editors.c
 * @brief   Every line editor, key by key: typing, LEFT/RIGHT, INS, DEL,
 *          CLEAR and the length limit (guidebook p. 1-12, 1-13). One table
 *          of key sequences runs in each editor, so they can be compared.
 *
 * Editors that hold a number (RANGE, ZOOM FACTORS, a matrix cell) are read
 * back after ENTER keeps the value.
 */
#include "unity.h"
#include <stdio.h>
#include <string.h>

#include "ui_test.h"
#include "graph.h"
#include "graph_ui_range.h"
#include "calc_state.h"
#include "calculator_core.h"
#include "expr_editor.h"
#include "prgm_exec.h"

void setUp(void) {}
void tearDown(void) {}

static char text[128];

/* ---- The editors: how to open each on an empty line, and read its text --- */

static void start(void)
{
    UiTest_Start();
    Graph_SetParamMode(false);
    Calc_SetInsertMode(false);
}

static void        open_home(void) { start(); }
static const char *read_home(void) { return ExprEditor_GetBuf(); }

static void open_yeq(void)
{
    start();
    UiTest_Press("Y=");
}
static const char *read_yeq(void) { return Graph_GetState()->equations[0]; }

static void open_param_yeq(void)
{
    start();
    Graph_SetParamMode(true);
    UiTest_Press("Y=");
}
static const char *read_param_yeq(void) { return Graph_GetState()->param_x[0]; }

static void open_range(void)   /* Xmax, emptied */
{
    start();
    UiTest_Press("RANGE DOWN CLEAR");
}
static const char *read_range(void)
{
    UiTest_Press("ENTER");
    snprintf(text, sizeof text, "%.15g", Graph_GetState()->x_max);
    return text;
}

static void open_zoom_factors(void)   /* XFact, emptied */
{
    start();
    UiTest_Press("ZOOM 4 CLEAR");
}
static const char *read_zoom_factors(void)
{
    UiTest_Press("ENTER");
    snprintf(text, sizeof text, "%.15g", ZoomFactors_GetX());
    return text;
}

static void open_matrix(void)   /* [A](1,1) */
{
    start();
    UiTest_Press("MATRX RIGHT ENTER");
}
static const char *read_matrix(void)
{
    UiTest_Press("ENTER");
    snprintf(text, sizeof text, "%.15g", CalcState_Get()->matrices[0].data[0][0]);
    return text;
}

static void open_prgm(void)   /* Prgm1, line 1, no name */
{
    start();
    Prgm_ClearSlot(0);
    UiTest_Press("PRGM RIGHT ENTER ENTER");
}
static const char *read_prgm(void) { return Prgm_GetBody(0); }

static void open_prgm_name(void)   /* naming Prgm1; ALPHA ends alpha-lock for digits */
{
    start();
    Prgm_ClearSlot(0);
    UiTest_Press("PRGM RIGHT ENTER ALPHA");
}
static const char *read_prgm_name(void)
{
    UiTest_Press("ENTER");
    return Prgm_GetName(0);
}

typedef struct {
    const char *name;
    void (*open)(void);
    const char *(*read)(void);
} Editor_t;

enum { HOME,
       YEQ,
       PARAM,
       RANGE,
       ZFACT,
       MATRIX,
       PRGM,
       NAME,
       EDITORS };

static const Editor_t k_editors[EDITORS] = {
    [HOME]   = {"Home", open_home, read_home},
    [YEQ]    = {"Y=", open_yeq, read_yeq},
    [PARAM]  = {"parametric Y=", open_param_yeq, read_param_yeq},
    [RANGE]  = {"RANGE", open_range, read_range},
    [ZFACT]  = {"ZOOM FACTORS", open_zoom_factors, read_zoom_factors},
    [MATRIX] = {"matrix", open_matrix, read_matrix},
    [PRGM]   = {"program editor", open_prgm, read_prgm},
    [NAME]   = {"program name", open_prgm_name, read_prgm_name},
};

/* Press @p keys in every editor and check its text; NULL: not checked there. */
static void run(const char *keys, const char *const expect[EDITORS])
{
    for (int e = 0; e < EDITORS; e++) {
        if (expect[e] == NULL) continue;
        k_editors[e].open();
        UiTest_Press(keys);
        char msg[96];
        snprintf(msg, sizeof msg, "%s: %s", k_editors[e].name, keys);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(expect[e], k_editors[e].read(), msg);
    }
}

/* ---- The key table ------------------------------------------------------------ */

static void test_typing(void)
{
    run("1 2 3", (const char *const[EDITORS]){"123", "123", "123", "123", "123", "123", "123", "123"});
}

/* Typing replaces the character at the cursor (p. 1-12). The program
 * name always inserts. */
static void test_typing_over(void)
{
    run("1 2 3 LEFT LEFT 9",
        (const char *const[EDITORS]){"193", "193", "193", "193", "193", "193", "193", "1923"});
}

/* INS inserts in front of the cursor (p. 1-13). Today INS leaves program
 * name entry (as any key it doesn't know does), so no name is kept. */
static void test_insert(void)
{
    run("1 2 3 LEFT LEFT INS 4",
        (const char *const[EDITORS]){"1423", "1423", "1423", "1423", "1423", "1423", "1423", ""});
}

/* DEL today deletes the character before the cursor, like a backspace. */
static void test_delete(void)
{
    run("1 2 3 LEFT DEL", (const char *const[EDITORS]){"13", "13", "13", "13", "13", "13", "13", "13"});
    run("1 2 3 DEL", (const char *const[EDITORS]){"12", "12", "12", "12", "12", "12", "12", "12"});
    run("1 2 LEFT LEFT DEL", (const char *const[EDITORS]){"12", "12", "12", "12", "12", "12", "12", "12"});
}

static void test_right_stops_at_the_end(void)
{
    run("1 2 LEFT LEFT RIGHT RIGHT RIGHT RIGHT 3",
        (const char *const[EDITORS]){"123", "123", "123", "123", "123", "123", "123", "123"});
}

/* CLEAR blanks the line (p. 1-12). A number field left empty keeps its
 * value; CLEAR on the program name cancels the new program (p. 8-4). */
static void test_clear(void)
{
    run("1 2 CLEAR", (const char *const[EDITORS]){"", "", "", "10", "4", "0", "", NULL});
}

/* The length limit: a full line takes no more. */
static void test_full_line(void)
{
    char keys[400] = "";
    for (int i = 0; i < 100; i++)
        strcat(keys, "1 ");
    char home[96], eq[63], num[16], line[48];
    memset(home, '1', sizeof home - 1), home[sizeof home - 1] = '\0';
    memset(eq, '1', sizeof eq - 1), eq[sizeof eq - 1]         = '\0';
    memset(line, '1', sizeof line - 1), line[sizeof line - 1] = '\0';
    snprintf(num, sizeof num, "%.15g", 111111111111111.0);
    run(keys, (const char *const[EDITORS]){home, eq, eq, num, num, num, line, "11111111"});
}

/* ---- Each editor's own keys --------------------------------------------------- */

/* X|T types X in function mode and T in parametric mode (p. 1-21). */
static void test_x_t(void)
{
    run("X|T", (const char *const[EDITORS]){"X", "X", "T", NULL, NULL, NULL, "X", NULL});
}

/* (-) in a number toggles its sign. RANGE then puts the cursor at the end;
 * the matrix editor leaves it on the same digit. */
static void test_negative_number(void)
{
    run("1 2 LEFT (-) 3", (const char *const[EDITORS]){NULL, NULL, NULL, "-123", NULL, "-13", NULL, NULL});
    run("1 (-) (-)", (const char *const[EDITORS]){NULL, NULL, NULL, "1", NULL, "1", NULL, NULL});
}

/* Y=: LEFT from the start goes to the = sign, which ENTER turns on and off;
 * RIGHT comes back to the start of the function (p. 3-4). */
static void test_yeq_equal_sign(void)
{
    open_yeq();
    UiTest_Press("1 2 LEFT LEFT LEFT");
    UiTest_Press("ENTER");
    TEST_ASSERT_FALSE(Graph_GetState()->enabled[0]);
    UiTest_Press("RIGHT 3");
    TEST_ASSERT_EQUAL_STRING("32", read_yeq());

    open_param_yeq();
    UiTest_Press("1 2 LEFT LEFT LEFT RIGHT 3");
    TEST_ASSERT_EQUAL_STRING("32", read_param_yeq());
}

/* A function may use matrix elements (p. 3-4; parametric: the same, p. 4-2). */
static void test_matrices_in_yeq(void)
{
    run("1 2nd 1", (const char *const[EDITORS]){NULL, "1[A]", "1[A]", NULL, NULL, NULL, NULL, NULL});
}

/* The cursor steps over a whole matrix name and a multi-byte symbol. */
static void test_cursor_over_symbols(void)
{
    open_home();
    UiTest_Press("2nd x^2 2nd 1 LEFT LEFT 5");   /* √[A] -> 5[A] */
    TEST_ASSERT_EQUAL_STRING("5[A]", read_home());
    open_yeq();
    UiTest_Press("2nd x^2 X|T LEFT LEFT 5");     /* √X -> 5X */
    TEST_ASSERT_EQUAL_STRING("5X", read_yeq());
    open_prgm();
    UiTest_Press("2nd x^2 X|T LEFT LEFT 5");     /* √X -> 5X */
    TEST_ASSERT_EQUAL_STRING("5X", read_prgm());
    open_prgm();
    UiTest_Press("2nd x^2 1 LEFT DEL");          /* the whole √ goes */
    TEST_ASSERT_EQUAL_STRING("1", read_prgm());
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_typing);
    RUN_TEST(test_typing_over);
    RUN_TEST(test_insert);
    RUN_TEST(test_delete);
    RUN_TEST(test_right_stops_at_the_end);
    RUN_TEST(test_clear);
    RUN_TEST(test_full_line);
    RUN_TEST(test_x_t);
    RUN_TEST(test_negative_number);
    RUN_TEST(test_yeq_equal_sign);
    RUN_TEST(test_matrices_in_yeq);
    RUN_TEST(test_cursor_over_symbols);
    return UNITY_END();
}
