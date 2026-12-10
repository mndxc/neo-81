/**
 * @file    test_prgm_keys.c
 * @brief   The program screens' less-travelled keys, pressed on the whole
 *          calculator: the ERASE screen as a menu (p. 8-8, 1-18), θ and the
 *          letters in the program menus (p. 8-4, 8-16), the title of a new
 *          program, the editor's other menus and long programs. The
 *          chapter's main path is test_prgm_screens'.
 */

#include "unity.h"
#include <stdio.h>
#include <string.h>
#include "ui_test.h"
#include "prgm_exec.h"
#include "calc_state.h"
#include "calc_store.h"
#include "expr_editor.h"
#include "graph.h"

#define THETA      "\xCE\xB8"
#define DOWN_ARROW "\xE2\x86\x93"
#define UP_ARROW   "\xE2\x86\x91"

static void start(void)
{
    UiTest_Start();
    for (uint8_t i = 0; i < PRGM_MAX_PROGRAMS; i++)
        Prgm_ClearSlot(i);
}

static bool screen_has(const char *text) { return strstr(UiTest_ScreenText(), text) != NULL; }

static void assert_screen_has(const char *text, const char *what)
{
    char msg[160];
    snprintf(msg, sizeof msg, "%s: \"%s\" on the screen", what, text);
    TEST_ASSERT_TRUE_MESSAGE(screen_has(text), msg);
}

static void program(uint8_t slot, const char *name, const char *body)
{
    Prgm_ClearSlot(slot);
    if (name) Prgm_SetName(slot, name);
    Prgm_SetBody(slot, body);
}

/* ---- The ERASE screen is a menu (p. 8-8, 1-18) ---------------------------------- */

/* An arrow moves to the other item and ENTER selects it, as in any menu
 * (p. 1-19); either returns to the Home screen (p. 8-8). */
static void test_erase_arrows_and_enter(void)
{
    start();
    program(0, "KEEP", "1");
    UiTest_Press("PRGM LEFT 1 ENTER");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), "ENTER on Do not erase");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("1", Prgm_GetBody(0), "ENTER on Do not erase keeps it");

    UiTest_Press("PRGM LEFT 1 DOWN UP ENTER");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("1", Prgm_GetBody(0), "DOWN UP: Do not erase again");

    UiTest_Press("PRGM LEFT 1 DOWN ENTER");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), "ENTER on Erase");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("", Prgm_GetBody(0), "ENTER on Erase erases it");
}

/* Leaving without a selection (p. 1-18): CLEAR returns to the ERASE list,
 * 2nd QUIT to the Home screen, a menu key shows its menu; none erases. */
static void test_erase_leaving(void)
{
    start();
    program(0, "KEEP", "1");
    UiTest_Press("PRGM LEFT 1 CLEAR");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_PRGM_MENU, UiTest_Mode(), "CLEAR: the ERASE list");
    assert_screen_has("1:Prgm1  KEEP  1", "CLEAR: the ERASE list");
    UiTest_Press("1 2nd CLEAR");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), "2nd QUIT");
    UiTest_Press("PRGM LEFT 1 MATH");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_MATH_MENU, UiTest_Mode(), "MATH: the MATH menu");
    UiTest_Press("2nd CLEAR");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("1", Prgm_GetBody(0), "nothing erased");
}

/* ---- θ and the letters select programs (p. 8-4, 8-7, 8-16) ----------------------- */

static void test_theta_selects(void)
{
    start();
    program(36, "LAST", "9" CALC_STORE_ARROW "A");
    UiTest_Press("PRGM ALPHA 3");   /* θ is ALPHA 3 */
    TEST_ASSERT_EQUAL_STRING_MESSAGE("Prgm" THETA, ExprEditor_GetBuf(), "EXEC, θ");
    CalcState_Get()->vars[0] = 0;
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(9, CalcState_Get()->vars[0], "Prgmθ ran");

    UiTest_Press("CLEAR PRGM RIGHT ALPHA 3");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_PRGM_EDITOR, UiTest_Mode(), "EDIT, θ");
    assert_screen_has("Prgm" THETA, "EDIT, θ: its edit screen");
}

/* In the editor's EXEC menu a letter or θ copies that program's call. */
static void test_editor_exec_letters(void)
{
    start();
    program(10, "SUBA", "1");
    UiTest_Press("PRGM RIGHT 1 ENTER PRGM LEFT ALPHA MATH");
    TEST_ASSERT_EQUAL_INT(MODE_PRGM_EDITOR, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("PrgmA", Prgm_GetBody(0));
    UiTest_Press("ENTER PRGM LEFT ALPHA 3");
    TEST_ASSERT_EQUAL_STRING("PrgmA\nPrgm" THETA, Prgm_GetBody(0));
}

/* ---- A new program's title ----------------------------------------------------- */

/* UP from the start of a new program's first command goes back to its title,
 * in alpha-lock; ENTER returns to the commands, kept. */
static void test_back_to_the_title(void)
{
    start();
    UiTest_Press("PRGM RIGHT 1");
    UiTest_PressAlphaKeys("AB");
    UiTest_Press("ENTER 7 LEFT UP");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_ALPHA_LOCK, UiTest_Mode(), "UP: the title, in alpha-lock");
    UiTest_PressAlphaKeys("C");
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_STRING("ABC", Prgm_GetName(0));
    TEST_ASSERT_EQUAL_INT(MODE_PRGM_EDITOR, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("7", Prgm_GetBody(0));
}

/* On the title, CLEAR goes back to the PRGM menu; another screen's key goes
 * to its screen (p. 8-5). */
static void test_title_leaving(void)
{
    start();
    UiTest_Press("PRGM RIGHT 1 CLEAR");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_PRGM_MENU, UiTest_Mode(), "CLEAR on the title");
    UiTest_Press("2nd CLEAR PRGM RIGHT 1 ALPHA GRAPH");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_GRAPH_FREE_CURSOR, UiTest_Mode(), "GRAPH on the title");
}

/* ---- The editor ---------------------------------------------------------------- */

/* "When you access another menu, it replaces the program edit screen
 * temporarily until you select an item" (p. 8-3): MATRX, an item, back. */
static void test_editor_matrx(void)
{
    start();
    UiTest_Press("PRGM RIGHT 1 ENTER MATRX");
    TEST_ASSERT_EQUAL_INT(MODE_MATRIX_MENU, UiTest_Mode());
    UiTest_Press("5 2nd 1");   /* det, then [A] */
    TEST_ASSERT_EQUAL_INT(MODE_PRGM_EDITOR, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("det [A]", Prgm_GetBody(0));
}

/* Lbl and Goto take a one-character label (p. 8-10, 8-11). */
static void test_label_one_character(void)
{
    start();
    UiTest_Press("PRGM RIGHT 1 ENTER PRGM 1 ALPHA MATH ALPHA MATRX");
    TEST_ASSERT_EQUAL_STRING("Lbl A", Prgm_GetBody(0));
    UiTest_Press("ENTER PRGM 2 1 2");
    TEST_ASSERT_EQUAL_STRING("Lbl A\nGoto 1", Prgm_GetBody(0));
}

/* A program longer than the screen scrolls, with ↓ and ↑ where the colon
 * is when there is more below or above. */
static void test_long_program(void)
{
    start();
    program(0, "LONG", "1\n2\n3\n4\n5\n6\n7\n8\n9\n10");
    UiTest_Press("PRGM RIGHT 1");
    assert_screen_has(DOWN_ARROW, "more below");
    TEST_ASSERT_FALSE_MESSAGE(screen_has(UP_ARROW), "nothing above");
    for (int i = 0; i < 9; i++)
        UiTest_Press("DOWN");
    assert_screen_has(":10", "the last command");
    assert_screen_has(UP_ARROW, "more above");
    TEST_ASSERT_FALSE_MESSAGE(screen_has(":1\n"), "the first is scrolled off");
    for (int i = 0; i < 9; i++)
        UiTest_Press("UP");
    assert_screen_has(":1\n", "back at the top");
    UiTest_Press("9");
    TEST_ASSERT_EQUAL_STRING("9\n2\n3\n4\n5\n6\n7\n8\n9\n10", Prgm_GetBody(0));
}

/* ---- Runner ------------------------------------------------------------------- */

void setUp(void) {}
void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_erase_arrows_and_enter);
    RUN_TEST(test_erase_leaving);
    RUN_TEST(test_theta_selects);
    RUN_TEST(test_editor_exec_letters);
    RUN_TEST(test_back_to_the_title);
    RUN_TEST(test_title_leaving);
    RUN_TEST(test_editor_matrx);
    RUN_TEST(test_label_one_character);
    RUN_TEST(test_long_program);
    return UNITY_END();
}
