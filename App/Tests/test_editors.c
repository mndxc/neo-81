/**
 * @file    test_editors.c
 * @brief   Every line editor, key by key: typing, LEFT/RIGHT, INS, DEL,
 *          CLEAR and the length limit (guidebook p. 1-12, 1-13). One table
 *          of key sequences runs in each editor, so they can be compared.
 *
 * Editors that hold a number (RANGE, ZOOM FACTORS, a matrix cell, a STAT
 * data value) are read back after ENTER keeps the value.
 */
#include "unity.h"
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ui_test.h"
#include "graph.h"
#include "graph_ui_range.h"
#include "calc_state.h"
#include "calculator_core.h"
#include "expr_editor.h"
#include "prgm_exec.h"
#include "ui_stat.h"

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

static void open_matrix(void)   /* [A](1,1): past the dimensions (p. 6-3) */
{
    start();
    UiTest_Press("MATRX RIGHT ENTER ENTER ENTER");
}
static const char *read_matrix(void)
{
    UiTest_Press("ENTER");
    snprintf(text, sizeof text, "%.15g", CalcState_Get()->matrices[0].data[0][0]);
    return text;
}

static void open_stat(void)   /* STAT data, the first X of no points */
{
    start();
    StatData_t none = {0};
    Stat_SetData(&none);
    UiTest_Press("2nd MATRX LEFT 1");
}
static const char *read_stat(void)   /* "": no point was made */
{
    UiTest_Press("ENTER");
    const StatData_t *d = Stat_GetData();
    if (d->list_len == 0) return "";
    snprintf(text, sizeof text, "%.15g", d->list_x[0]);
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
       STAT,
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
    [STAT]   = {"STAT data", open_stat, read_stat},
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

/* A line loaded into the editor (recall, Goto Error) keeps at most
 * MAX_EXPR_LEN - 1 characters, leaving room for the NUL. */
static void test_load_keeps_what_fits(void)
{
    char s[MAX_EXPR_LEN + 8];
    for (size_t n = MAX_EXPR_LEN - 1; n <= MAX_EXPR_LEN + 1; n++) {
        memset(s, '1', n);
        s[n] = '\0';
        ExprEditor_LoadStr(s);
        TEST_ASSERT_EQUAL_size_t(MAX_EXPR_LEN - 1, strlen(ExprEditor_GetBuf()));
    }
    ExprEditor_Clear();
}

static void test_typing(void)
{
    run("1 2 3", (const char *const[EDITORS]){"123", "123", "123", "123", "123", "123", "123", "123", "123"});
}

/* Typing replaces the character at the cursor (p. 1-12). */
static void test_typing_over(void)
{
    run("1 2 3 LEFT LEFT 9",
        (const char *const[EDITORS]){"193", "193", "193", "193", "193", "193", "193", "193", "193"});
}

/* INS inserts in front of the cursor (p. 1-13). */
static void test_insert(void)
{
    run("1 2 3 LEFT LEFT INS 4",
        (const char *const[EDITORS]){"1423", "1423", "1423", "1423", "1423", "1423", "1423", "1423", "1423"});
}

/* An insert ends with INS again or a cursor-movement key (p. 1-13, step 4):
 * after RIGHT the 9 types over the 3. */
static void test_an_arrow_ends_the_insert(void)
{
    run("1 2 3 LEFT LEFT INS 4 RIGHT 9",
        (const char *const[EDITORS]){"1429", "1429", "1429", "1429", "1429", "1429", "1429", "1429", "1429"});
    run("1 2 3 LEFT LEFT INS 4 INS 9",
        (const char *const[EDITORS]){"1493", "1493", "1493", "1493", "1493", "1493", "1493", "1493", "1493"});
    open_yeq();
    UiTest_Press("INS DOWN");
    TEST_ASSERT_FALSE(Calc_GetInsertMode());
    UiTest_Press("UP");   /* Y= keeps its row: back to Y1 for the other tests */
}

/* DEL deletes the character at the cursor (p. 1-12, 1-13: "position the
 * cursor on the character ... you want to delete"). After the last
 * character there is none, so DEL does nothing. */
static void test_delete(void)
{
    run("1 2 3 LEFT DEL", (const char *const[EDITORS]){"12", "12", "12", "12", "12", "12", "12", "12", "12"});
    run("1 2 3 DEL", (const char *const[EDITORS]){"123", "123", "123", "123", "123", "123", "123", "123", "123"});
    run("1 2 LEFT LEFT DEL", (const char *const[EDITORS]){"2", "2", "2", "2", "2", "2", "2", "2", "2"});
    run("1 2 3 LEFT LEFT DEL DEL", (const char *const[EDITORS]){"1", "1", "1", "1", "1", "1", "1", "1", "1"});
}

/* A function's name is one symbol: the cursor steps over it, DEL deletes
 * it whole (p. 1-13: "All the characters of a symbol that is represented
 * by a group of characters (such as log or sin) are deleted together"),
 * and typing over it replaces it whole. */
static void test_functions_are_one_symbol(void)
{
    run("2 SIN 3 LEFT LEFT DEL",
        (const char *const[EDITORS]){"23", "23", "23", NULL, NULL, NULL, "23", NULL});
    run("SIN 2 LEFT LEFT 5", (const char *const[EDITORS]){"52", "52", "52", NULL, NULL, NULL, "52", NULL});
    run("LOG 2 LEFT LEFT INS 5",
        (const char *const[EDITORS]){"5log 2", "5log 2", "5log 2", NULL, NULL, NULL, "5log 2", NULL});
}

/* Typing a function over a character replaces it, as a digit does
 * (p. 1-12: "Normal entry types over the character or symbol where the
 * cursor is"). */
static void test_typing_a_function_over(void)
{
    run("2 3 LEFT COS", (const char *const[EDITORS]){"2cos ", "2cos ", "2cos ", NULL, NULL, NULL, "2cos ", NULL});
}

/* Every symbol a key types as a group of characters is one symbol too, even
 * where keys could type the same characters one at a time (p. 1-13): Ans,
 * x², x⁻¹, the E of EE, 10^ and the STO arrow. Letters typed one at a time
 * stay letters. */
static void test_every_key_symbol_is_one_symbol(void)
{
    static const char *const keys[] = {"2nd (-)", "x^2", "x^-1", "EE", "2nd LOG"};
    for (size_t k = 0; k < sizeof keys / sizeof keys[0]; k++) {
        char seq[48];
        snprintf(seq, sizeof seq, "1 %s 2 LEFT LEFT DEL", keys[k]);
        run(seq, (const char *const[EDITORS]){"12", "12", "12", NULL, NULL, NULL, "12", NULL});
    }
    run("1 STO LEFT DEL", (const char *const[EDITORS]){"1", NULL, NULL, NULL, NULL, NULL, "1", NULL});
    run("ALPHA MATH ALPHA LOG ALPHA LN LEFT DEL",   /* A, N, S */
        (const char *const[EDITORS]){"AN", "AN", "AN", NULL, NULL, NULL, "AN", NULL});
}

static void test_right_stops_at_the_end(void)
{
    run("1 2 LEFT LEFT RIGHT RIGHT RIGHT RIGHT 3",
        (const char *const[EDITORS]){"123", "123", "123", "123", "123", "123", "123", "123", "123"});
}

/* CLEAR blanks the line (p. 1-12). A number field left empty keeps its
 * value; CLEAR on the program name cancels the new program (p. 8-4). */
static void test_clear(void)
{
    run("1 2 CLEAR", (const char *const[EDITORS]){"", "", "", "10", "4", "0", "", NULL, ""});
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
    run(keys, (const char *const[EDITORS]){home, eq, eq, num, num, num, line, "11111111", num});
}

/* ---- Each editor's own keys --------------------------------------------------- */

/* X|T types X in function mode and T in parametric mode (p. 1-21). */
static void test_x_t(void)
{
    run("X|T", (const char *const[EDITORS]){"X", "X", "T", NULL, NULL, NULL, "X", NULL});
}

/* (-) in a number toggles its sign. RANGE then puts the cursor at the end;
 * a matrix cell and STAT data leave it on the same digit. */
static void test_negative_number(void)
{
    run("1 2 LEFT (-) 3", (const char *const[EDITORS]){NULL, NULL, NULL, "-123", NULL, "-13", NULL, NULL, "-13"});
    run("1 (-) (-)", (const char *const[EDITORS]){NULL, NULL, NULL, "1", NULL, "1", NULL, NULL, "1"});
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
    UiTest_Press("2nd x^2 1 LEFT LEFT DEL");     /* the whole √ goes */
    TEST_ASSERT_EQUAL_STRING("1", read_prgm());
}

/* A program holds 512 bytes (with its NUL, PRGM_BODY_LEN): once full, keys,
 * menu items and a new line are refused, and nothing typed is lost on save.
 * Ten full lines of 47 characters are 479 bytes with their newlines; the
 * eleventh line takes 31 characters, then the program is full. */
static void test_full_program(void)
{
    open_prgm();
    for (int line = 0; line < 10; line++) {
        for (int i = 0; i < 47; i++)
            UiTest_Press("1");
        UiTest_Press("ENTER");
    }
    for (int i = 0; i < 40; i++)
        UiTest_Press("2");
    const char *body = read_prgm();
    TEST_ASSERT_EQUAL_UINT(PRGM_BODY_LEN - 1, strlen(body));
    const char *last = strrchr(body, '\n') + 1;
    TEST_ASSERT_EQUAL_UINT(31, strlen(last));
    TEST_ASSERT_EQUAL('2', last[0]);

    UiTest_Press("ENTER");          /* no room for a new line */
    UiTest_Press("PRGM ENTER");     /* nor for CTL's If */
    UiTest_Press("2nd x^2");        /* nor for a function */
    TEST_ASSERT_EQUAL_UINT(PRGM_BODY_LEN - 1, strlen(read_prgm()));
    TEST_ASSERT_EQUAL_PTR(NULL, strstr(read_prgm(), "If"));

    UiTest_Press("DEL INS 3");      /* ENTER left the cursor at the line's start: */
    body = read_prgm();             /* room again after a delete */
    TEST_ASSERT_EQUAL_UINT(PRGM_BODY_LEN - 1, strlen(body));
    TEST_ASSERT_EQUAL('3', strrchr(body, '\n')[1]);
}

/* ---- Every menu item ---------------------------------------------------------- */

/* Text of two characters or more: one symbol on the TI-81 (key_text.c). */
static bool typed_as_one_symbol(const char *t)
{
    int chars = 0;
    for (const char *p = t; *p; p++)
        if (((unsigned char)*p & 0xC0) != 0x80) chars++;
    return chars >= 2;
}

/* Each menu item that types such text is one symbol: from the end of the
 * line one LEFT reaches the start and DEL deletes it all. A menu entry
 * missing from key_text.c's list fails here. */
static void test_every_menu_item_is_one_symbol(void)
{
    static const struct {
        int         editor;
        const char *open;
        int         items;
    } menus[] = {
        {HOME, "MATH", 8},
        {HOME, "MATH RIGHT", 4},
        {HOME, "MATH RIGHT RIGHT", 6},
        {HOME, "MATH RIGHT RIGHT RIGHT", 3},
        {HOME, "2nd MATH", 6},
        {HOME, "MATRX", 6},
        {HOME, "2nd PRGM", 7},
        {HOME, "2nd VARS", 10},
        {HOME, "2nd VARS RIGHT", 8},
        {HOME, "2nd VARS LEFT", 8},
        {HOME, "VARS", 7},
        {HOME, "VARS RIGHT", 5},
        {HOME, "VARS RIGHT RIGHT", 3},
        {HOME, "VARS RIGHT RIGHT RIGHT", 7},
        {HOME, "VARS LEFT", 10},
        {HOME, "2nd MATRX", 5},
        {HOME, "2nd MATRX RIGHT", 3},
        {HOME, "2nd MATRX LEFT DOWN", 3},
        {PRGM, "PRGM", 8},
        {PRGM, "PRGM RIGHT", 5},
        {PRGM, "MODE", 7},
        {PRGM, "MODE RIGHT", 10},
    };
    int symbols = 0;
    for (size_t m = 0; m < sizeof menus / sizeof menus[0]; m++) {
        const Editor_t *e = &k_editors[menus[m].editor];
        for (int i = 0; i < menus[m].items; i++) {
            char keys[160];
            snprintf(keys, sizeof keys, "%s", menus[m].open);
            for (int k = 0; k < i; k++)
                strcat(keys, " DOWN");
            strcat(keys, " ENTER");
            e->open();
            UiTest_Press(keys);
            char typed[64];
            snprintf(typed, sizeof typed, "%s", e->read());
            if (!typed_as_one_symbol(typed)) continue;
            symbols++;
            UiTest_Press("LEFT DEL");
            char msg[256];   /* room for both strings (GCC's -Wformat-truncation) */
            snprintf(msg, sizeof msg, "%s: \"%s\" is not one symbol", keys, typed);
            TEST_ASSERT_EQUAL_STRING_MESSAGE("", e->read(), msg);
        }
    }
    TEST_ASSERT_GREATER_THAN(40, symbols);   /* the menus were really reached */
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_load_keeps_what_fits);
    RUN_TEST(test_typing);
    RUN_TEST(test_typing_over);
    RUN_TEST(test_insert);
    RUN_TEST(test_an_arrow_ends_the_insert);
    RUN_TEST(test_delete);
    RUN_TEST(test_functions_are_one_symbol);
    RUN_TEST(test_typing_a_function_over);
    RUN_TEST(test_every_key_symbol_is_one_symbol);
    RUN_TEST(test_right_stops_at_the_end);
    RUN_TEST(test_clear);
    RUN_TEST(test_full_line);
    RUN_TEST(test_full_program);
    RUN_TEST(test_x_t);
    RUN_TEST(test_negative_number);
    RUN_TEST(test_yeq_equal_sign);
    RUN_TEST(test_matrices_in_yeq);
    RUN_TEST(test_cursor_over_symbols);
    RUN_TEST(test_every_menu_item_is_one_symbol);
    return UNITY_END();
}
