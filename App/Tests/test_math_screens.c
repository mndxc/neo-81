/**
 * @file    test_math_screens.c
 * @brief   Guidebook chapter 2 key by key on the whole calculator: the MATH
 *          menus (p. 2-3), each one's examples (MATH p. 2-4, NUM p. 2-6,
 *          HYP p. 2-7, PRB p. 2-8), the TEST menu (p. 2-9) and the
 *          relational operators (p. 2-10). The functions' arithmetic over
 *          many arguments is test_calc_engine's.
 */

#include "unity.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui_test.h"
#include "calc_state.h"
#include "calc_store.h"
#include "calc_engine.h"
#include "expr_editor.h"
#include "graph.h"
#include "prgm_exec.h"
#include "ui_error.h"

#define STO   CALC_STORE_ARROW
#define INV   CALC_SYM_INV
#define THETA "\xCE\xB8"
#define DEG   "\xC2\xB0"

static double *var(char c) { return &CalcState_Get()->vars[c - 'A']; }

void setUp(void) {}
void tearDown(void) {}

static void start(void)
{
    UiTest_Start();
    Prgm_ClearSlot(0);
}

static bool screen_has(const char *text) { return strstr(UiTest_ScreenText(), text) != NULL; }

static void assert_screen_has(const char *text, const char *what)
{
    char msg[160];
    snprintf(msg, sizeof msg, "%s: \"%s\" on the screen", what, text);
    TEST_ASSERT_TRUE_MESSAGE(screen_has(text), msg);
}

/* @p keys on a blank Home line copy @p typed and leave the menu. */
static void copies(const char *keys, const char *typed)
{
    UiTest_Press("CLEAR");
    UiTest_Press(keys);
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), keys);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(typed, ExprEditor_GetBuf(), keys);
}

/* @p keys, then ENTER, on a blank Home line: the result is @p shown. */
static void home(const char *keys, const char *shown)
{
    UiTest_Press("CLEAR");
    UiTest_Press(keys);
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), keys);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(shown, UiTest_LastResult(), keys);
}

/* The newest Home entry shows @p line above its result. */
static void assert_entry_shown(const char *line)
{
    for (int row = 0; row < 8; row++)
        if (strcmp(UiTest_ScreenRow(row), line) == 0) return;
    char msg[96];
    snprintf(msg, sizeof msg, "\"%s\" on the Home screen", line);
    TEST_FAIL_MESSAGE(msg);
}

/* ---- The MATH menus (p. 2-3) ------------------------------------------------- */

/* The four menus and their items, named as the guidebook names them. */
static void test_menus(void)
{
    start();
    UiTest_Press("MATH");
    TEST_ASSERT_EQUAL_INT(MODE_MATH_MENU, UiTest_Mode());
    assert_screen_has("MATH", "the menu names");
    assert_screen_has("NUM", "the menu names");
    assert_screen_has("HYP", "the menu names");
    assert_screen_has("PRB", "the menu names");
    static const char *const math[] = {"1:R\xE2\x96\xB6P(", "2:P\xE2\x96\xB6R(", "3:\xC2\xB3",
                                       "4:\xC2\xB3\xE2\x88\x9A(", "5:!", ("6:" DEG)};
    for (int i = 0; i < 6; i++)
        assert_screen_has(math[i], "MATH");
    UiTest_Press("DOWN DOWN DOWN DOWN DOWN DOWN DOWN");
    assert_screen_has("8:NDeriv(", "MATH, scrolled");

    UiTest_Press("RIGHT");
    static const char *const num[] = {"1:Round(", "2:IPart", "3:FPart", "4:Int"};
    for (int i = 0; i < 4; i++)
        assert_screen_has(num[i], "NUM");
    UiTest_Press("RIGHT");
    static const char *const hyp[] = {"1:sinh", "2:cosh", "3:tanh",
                                      "4:sinh" INV, "5:cosh" INV, "6:tanh" INV};
    for (int i = 0; i < 6; i++)
        assert_screen_has(hyp[i], "HYP");
    UiTest_Press("RIGHT");
    static const char *const prb[] = {"1:Rand", "2:nPr", "3:nCr"};
    for (int i = 0; i < 3; i++)
        assert_screen_has(prb[i], "PRB");
    UiTest_Press("RIGHT");
    assert_screen_has("1:R\xE2\x96\xB6P(", "RIGHT from PRB is MATH");
    UiTest_Press("LEFT");
    assert_screen_has("1:Rand", "LEFT from MATH is PRB (p. 2-8)");
    UiTest_Press("CLEAR");
}

/* Selecting an item copies its name to the cursor (p. 2-3). */
static void test_items_copy_their_names(void)
{
    static const struct {
        const char *keys, *typed;
    } items[] = {
        {"MATH 1", CALC_SYM_R_TO_P "("},
        {"MATH 2", CALC_SYM_P_TO_R "("},
        {"MATH 3", CALC_SYM_CUBE},
        {"MATH 4", CALC_SYM_CBRT "("},
        {"MATH 5", "!"},
        {"MATH 6", DEG},
        {"MATH 7", "r"},
        {"MATH 8", "NDeriv("},
        {"MATH DOWN DOWN DOWN DOWN DOWN DOWN DOWN ENTER", "NDeriv("},
        {"MATH RIGHT 1", "Round("},
        {"MATH RIGHT 2", "IPart "},
        {"MATH RIGHT 3", "FPart "},
        {"MATH RIGHT 4", "Int "},
        {"MATH RIGHT RIGHT 1", "sinh "},
        {"MATH RIGHT RIGHT 2", "cosh "},
        {"MATH RIGHT RIGHT 3", "tanh "},
        {"MATH RIGHT RIGHT 4", "sinh" INV " "},
        {"MATH RIGHT RIGHT 5", "cosh" INV " "},
        {"MATH RIGHT RIGHT 6", "tanh" INV " "},
        {"MATH LEFT 1", "Rand"},
        {"MATH LEFT 2", " nPr "},
        {"MATH LEFT 3", " nCr "},
    };
    start();
    for (size_t i = 0; i < sizeof items / sizeof items[0]; i++)
        copies(items[i].keys, items[i].typed);

    /* at the cursor, in the middle of a line */
    UiTest_Press("CLEAR 2 + 5 LEFT LEFT MATH 5");
    TEST_ASSERT_EQUAL_STRING("2!+5", ExprEditor_GetBuf());
}

/* Leaving without a selection (p. 2-3): CLEAR returns to the screen where
 * you were, 2nd QUIT to the Home screen, and another screen's key goes
 * there. From the Y= editor and a program the item goes there. */
static void test_leaving(void)
{
    start();
    UiTest_Press("CLEAR 2 MATH CLEAR");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("2", ExprEditor_GetBuf());
    UiTest_Press("MATH MATH");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), "MATH again leaves");

    UiTest_Press("Y= MATH");
    TEST_ASSERT_EQUAL_INT(MODE_MATH_MENU, UiTest_Mode());
    UiTest_Press("CLEAR");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_GRAPH_YEQ, UiTest_Mode(), "CLEAR returns to Y=");
    UiTest_Press("MATH 2nd CLEAR");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), "QUIT goes Home");

    UiTest_Press("MATH Y=");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_GRAPH_YEQ, UiTest_Mode(), "Y= from the menu");
    UiTest_Press("2nd CLEAR MATH GRAPH");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_GRAPH_FREE_CURSOR, UiTest_Mode(), "GRAPH from the menu");
    UiTest_Press("2nd CLEAR");

    /* Y1=sinh X, typed from the menu */
    UiTest_Press("Y= CLEAR MATH RIGHT RIGHT 1 X|T");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_YEQ, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("sinh X", Graph_GetState()->equations[0]);
    UiTest_Press("2nd CLEAR");

    /* in a program */
    UiTest_Press("PRGM RIGHT 1");
    UiTest_PressAlphaKeys("M");
    UiTest_Press("ENTER 4 MATH LEFT 3 2 MATH CLEAR");
    TEST_ASSERT_EQUAL_INT(MODE_PRGM_EDITOR, UiTest_Mode());
    UiTest_Press("2nd CLEAR");
    TEST_ASSERT_EQUAL_STRING("4 nCr 2", Prgm_GetBody(0));
}

/* ---- The MATH menu (p. 2-4, 2-5) --------------------------------------------- */

/* R▶P( stores R and θ, P▶R( X and Y. */
static void test_conversions(void)
{
    start();
    home("MATH 1 (-) 1 ALPHA . 0 ) ", "1");
    assert_entry_shown(CALC_SYM_R_TO_P "(" CALC_SYM_NEG "1,0)");
    home("ALPHA 3", "3.141592654");   /* θ */
    home("MATH 2 1 ALPHA . 2nd ^ )", CALC_SYM_NEG "1");
    UiTest_Press("CLEAR ALPHA");
    UiTest_PressAlphaKeys("Y");
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_STRING("0", UiTest_LastResult());
}

/* Cube, cube root, factorial; ° and r whatever the angle MODE. */
static void test_math_examples(void)
{
    start();
    home("5 MATH 3", "125");
    assert_entry_shown("5\xC2\xB3");
    home("MATH 4 1 2 5", "5");
    home("6 MATH 5", "720");
    home("SIN 4 5 MATH 6", ".7071067812");
    assert_entry_shown("sin 45" DEG);
    home("SIN 2 MATH 7", ".9092974268");
    assert_entry_shown("sin 2r");

    CalcState_Get()->degrees = true;
    home("SIN 2 MATH 7", ".9092974268");
    home("SIN 4 5 MATH 6", ".7071067812");
    CalcState_Get()->degrees = false;
}

/* NDeriv(X³,.001) at X=5 (p. 2-4): the slope of the secant through
 * X-ΔX and X+ΔX, for the current value of X (p. 2-5). */
static void test_nderiv(void)
{
    start();
    home("5 STO X|T", "5");
    TEST_ASSERT_EQUAL_DOUBLE(5.0, *var('X'));
    home("MATH 8 X|T MATH 3 ALPHA . . 0 0 1 )", "75.000001");
    assert_entry_shown("NDeriv(X\xC2\xB3,.001)");

    home("2 STO X|T", "2");
    home("MATH 8 X|T x^2 ALPHA . . 1 )", "4");   /* (2.1²-1.9²)/.2 */
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(2.0, *var('X'), "X is not changed");

    /* in a function: X is the graph's */
    CalcResult_t r = Calc_EvaluateAt(CalcState_Get(), "NDeriv(X\xC2\xB3,.001)", 1.0);
    TEST_ASSERT_EQUAL_INT(CALC_OK, r.error);
    TEST_ASSERT_DOUBLE_WITHIN(1e-5, 3.0, r.value);
}

/* ---- The NUM menu (p. 2-6) --------------------------------------------------- */

static void test_num_examples(void)
{
    start();
    home("MATH RIGHT 1 (-) 2 3 . 4 5 ALPHA . 1 )", CALC_SYM_NEG "23.5");
    assert_entry_shown("Round(" CALC_SYM_NEG "23.45,1)");
    home("MATH RIGHT 2 (-) 2 3 . 4 5", CALC_SYM_NEG "23");
    assert_entry_shown("IPart " CALC_SYM_NEG "23.45");
    home("MATH RIGHT 3 (-) 2 3 . 4 5", CALC_SYM_NEG ".45");
    home("MATH RIGHT 4 (-) 2 3 . 4 5", CALC_SYM_NEG "24");
    assert_entry_shown("Int " CALC_SYM_NEG "23.45");
    home("MATH RIGHT 4 2 3 . 4 5", "23");
    home("MATH RIGHT 2 2 3 . 4 5", "23");

    /* one argument: ten digits (p. 2-6) */
    home("MATH RIGHT 1 2 / 3 )", ".6666666667");
    home("MATH RIGHT 1 2 . 5 ALPHA . 0 )", "3");
}

/* ---- The HYP menu (p. 2-7) --------------------------------------------------- */

static void test_hyp_examples(void)
{
    start();
    home("MATH RIGHT RIGHT 1 . 5", ".5210953055");
    assert_entry_shown("sinh .5");
    home("MATH RIGHT RIGHT 2 . 5", "1.127625965");
    home("MATH RIGHT RIGHT 3 . 5", ".4621171573");
    home("MATH RIGHT RIGHT 4 5", "2.312438341");
    assert_entry_shown("sinh" INV " 5");
    home("MATH RIGHT RIGHT 5 5", "2.29243167");
    home("MATH RIGHT RIGHT 6 . 5", ".5493061443");
}

/* ---- The PRB menu (p. 2-8) --------------------------------------------------- */

static double rand_now(void)
{
    UiTest_Press("CLEAR MATH LEFT 1 ENTER");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    return atof(UiTest_LastResult());
}

/* 3/Rand is more than 3; Rand is between 0 and 1. A seed stored to Rand
 * repeats its sequence; 0 is the factory seed, which RESET restores. */
static void test_rand(void)
{
    start();
    UiTest_Press("CLEAR 3 / MATH LEFT 1 ENTER");
    TEST_ASSERT_TRUE_MESSAGE(atof(UiTest_LastResult()) > 3.0, "3/Rand > 3");
    assert_entry_shown("3/Rand");

    for (int i = 0; i < 20; i++) {
        UiTest_Press("CLEAR MATH LEFT 1 ENTER");
        double v = atof(UiTest_LastResult());
        TEST_ASSERT_TRUE_MESSAGE(v > 0.0 && v < 1.0, "0 < Rand < 1");
    }

    UiTest_Press("CLEAR ALPHA ALPHA 2");   /* ALPHA again cancels alpha (p. 1-3) */
    TEST_ASSERT_EQUAL_STRING("2", ExprEditor_GetBuf());
    UiTest_Press("CLEAR 0 STO ALPHA MATH LEFT 1");   /* p. 2-8: ALPHA cancels STO's alpha */
    TEST_ASSERT_EQUAL_STRING("0" STO "Rand", ExprEditor_GetBuf());
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    assert_entry_shown("0" STO "Rand");
    double first  = rand_now();
    double second = rand_now();
    UiTest_Press("CLEAR 0 STO ALPHA MATH LEFT 1 ENTER");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(first, rand_now(), "0→Rand repeats the sequence");
    TEST_ASSERT_EQUAL_DOUBLE(second, rand_now());

    UiTest_Press("CLEAR 7 STO ALPHA MATH LEFT 1 ENTER");
    double seven = rand_now();
    TEST_ASSERT_TRUE_MESSAGE(seven != first, "another seed, another sequence");
    UiTest_Press("CLEAR 7 STO ALPHA MATH LEFT 1 ENTER");
    TEST_ASSERT_EQUAL_DOUBLE(seven, rand_now());

    start();   /* RESET */
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(first, rand_now(), "RESET restores the factory seed");
}

static void test_permutations(void)
{
    start();
    home("4 MATH LEFT 2 3", "24");
    assert_entry_shown("4 nPr 3");
    home("4 MATH LEFT 3 3", "4");
    assert_entry_shown("4 nCr 3");

    /* nonnegative integers only (p. 2-8) */
    static const char *const bad[] = {"4 . 5 MATH LEFT 2 3", "(-) 4 MATH LEFT 3 3"};
    for (int i = 0; i < 2; i++) {
        UiTest_Press("CLEAR");
        UiTest_Press(bad[i]);
        UiTest_Press("ENTER");
        TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_ERROR_SCREEN, UiTest_Mode(), bad[i]);
        UiTest_Press("2");   /* Quit */
    }
}

/* ---- The TEST menu (p. 2-9, 2-10) -------------------------------------------- */

static void test_test_menu(void)
{
    static const char *const labels[] = {"1:=", "2:\xE2\x89\xA0", "3:>",
                                         "4:\xE2\x89\xA5", "5:<", "6:\xE2\x89\xA4"};
    start();
    UiTest_Press("2nd MATH");
    TEST_ASSERT_EQUAL_INT(MODE_TEST_MENU, UiTest_Mode());
    assert_screen_has("TEST", "the menu name");
    for (int i = 0; i < 6; i++)
        assert_screen_has(labels[i], "TEST");
    UiTest_Press("CLEAR");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());

    /* leaving: CLEAR back to Y=, QUIT Home, GRAPH to the graph */
    UiTest_Press("Y= 2nd MATH CLEAR");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_GRAPH_YEQ, UiTest_Mode(), "CLEAR returns to Y=");
    UiTest_Press("2nd MATH 2nd CLEAR");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), "QUIT goes Home");
    UiTest_Press("2nd MATH GRAPH");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_GRAPH_FREE_CURSOR, UiTest_Mode(), "GRAPH from the menu");
    UiTest_Press("2nd CLEAR");

    /* Y1=X<0, typed from the menu (p. 9-4) */
    UiTest_Press("Y= CLEAR X|T 2nd MATH 5 0");
    TEST_ASSERT_EQUAL_STRING("X<0", Graph_GetState()->equations[0]);
    UiTest_Press("CLEAR 2nd CLEAR");
}

/* With 8 in J: J=8 1, J≠8 0, J>8 0, J≥8 1, J<8 0, J≤8 1 (p. 2-10). */
static void test_relational_examples(void)
{
    static const char *const ops[]    = {"=", "\xE2\x89\xA0", ">", "\xE2\x89\xA5", "<", "\xE2\x89\xA4"};
    static const char *const result[] = {"1", "0", "0", "1", "0", "1"};
    start();
    *var('J') = 8.0;
    for (int i = 0; i < 6; i++) {
        char keys[32], line[16];
        UiTest_Press("CLEAR ALPHA");
        UiTest_PressAlphaKeys("J");
        snprintf(keys, sizeof keys, "2nd MATH %d 8 ENTER", i + 1);
        UiTest_Press(keys);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(result[i], UiTest_LastResult(), ops[i]);
        snprintf(line, sizeof line, "J%s8", ops[i]);
        assert_entry_shown(line);
    }
    /* the lowest priority (p. 2-10) */
    home("2 + 2 + 2 2nd MATH 1 5", "0");
    home("2 + ( 2 + 2 ) 2nd MATH 1 6", "1");
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_menus);
    RUN_TEST(test_items_copy_their_names);
    RUN_TEST(test_leaving);
    RUN_TEST(test_conversions);
    RUN_TEST(test_math_examples);
    RUN_TEST(test_nderiv);
    RUN_TEST(test_num_examples);
    RUN_TEST(test_hyp_examples);
    RUN_TEST(test_rand);
    RUN_TEST(test_permutations);
    RUN_TEST(test_test_menu);
    RUN_TEST(test_relational_examples);
    return UNITY_END();
}
