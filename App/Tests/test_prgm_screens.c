/**
 * @file    test_prgm_screens.c
 * @brief   Guidebook chapter 8 key by key on the whole calculator: the PRGM
 *          menus (p. 8-2), entering a program (p. 8-4, 8-5), editing it
 *          (p. 8-6), running it from the Home screen (p. 8-7), erasing it
 *          (p. 8-8), the instruction menus of the program editor (p. 8-9,
 *          8-16, 8-18) and the sample program (p. 8-14). What the
 *          instructions do when run is test_prgm_exec's.
 */

#include "unity.h"
#include <stdio.h>
#include <string.h>
#include "ui_test.h"
#include "prgm_exec.h"
#include "calc_state.h"
#include "calc_engine.h"
#include "calc_store.h"
#include "expr_editor.h"
#include "graph.h"
#include "ui_error.h"

#define STO   CALC_STORE_ARROW
#define THETA "\xCE\xB8"

static double *var(char c) { return &CalcState_Get()->vars[c - 'A']; }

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

/* A program in slot @p slot, as if typed earlier. */
static void program(uint8_t slot, const char *name, const char *body)
{
    Prgm_ClearSlot(slot);
    if (name) Prgm_SetName(slot, name);
    Prgm_SetBody(slot, body);
}

/* ---- The PRGM menus (p. 8-2) ------------------------------------------------- */

/* EXEC, EDIT and ERASE, each listing Prgm1 … Prgmθ with their titles;
 * LEFT from EXEC is ERASE. CLEAR and PRGM leave. */
static void test_menus(void)
{
    start();
    program(0, "HELLO", "Disp 1");
    UiTest_Press("PRGM");
    TEST_ASSERT_EQUAL_INT(MODE_PRGM_MENU, UiTest_Mode());
    assert_screen_has("EXEC", "PRGM");
    assert_screen_has("1:Prgm1  HELLO", "EXEC, a titled program");
    assert_screen_has("2:Prgm2", "EXEC, an empty one");
    for (int i = 0; i < 36; i++)
        UiTest_Press("DOWN");
    assert_screen_has(THETA ":Prgm" THETA, "EXEC, the last");
    UiTest_Press("RIGHT");
    assert_screen_has("1:Prgm1  HELLO", "EDIT");
    UiTest_Press("CLEAR");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    UiTest_Press("PRGM PRGM");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
}

/* ---- Running a program (p. 8-7) ---------------------------------------------- */

/* EXEC copies the program's name, Prgm1, to the Home screen, not its title
 * (p. 8-7); ENTER runs it, and Done shows when it has no output of its own.
 * A letter key selects programs A to Z. */
static void test_exec(void)
{
    start();
    program(0, "AREA", "5" STO "A");
    *var('A') = 0;
    UiTest_Press("PRGM 1");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("Prgm1", ExprEditor_GetBuf());
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_DOUBLE(5.0, *var('A'));
    TEST_ASSERT_EQUAL_STRING("Done", UiTest_LastResult());

    program(10, NULL, "7" STO "A");   /* PrgmA: ALPHA MATH */
    UiTest_Press("CLEAR PRGM ALPHA MATH ENTER");
    TEST_ASSERT_EQUAL_DOUBLE(7.0, *var('A'));
}

/* ---- Entering a program (p. 8-4, 8-5) ---------------------------------------- */

/* EDIT, an empty program: the title, in alpha-lock; ALPHA ends alpha-lock
 * for a digit. ENTER goes to the first command. Each ENTER starts the
 * next command. */
static void test_entering(void)
{
    start();
    UiTest_Press("PRGM RIGHT 1");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_ALPHA_LOCK, UiTest_Mode(), "the title is typed in alpha-lock");
    UiTest_PressAlphaKeys("AREA");
    UiTest_Press("ALPHA 2");
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_STRING("AREA2", Prgm_GetName(0));
    TEST_ASSERT_EQUAL_INT(MODE_PRGM_EDITOR, UiTest_Mode());
    assert_screen_has("Prgm1", "the edit screen");

    UiTest_Press("3 STO");           /* alpha is on after STO (p. 1-20) */
    UiTest_PressAlphaKeys("R");
    UiTest_Press("ENTER 2nd ^");     /* π */
    UiTest_Press("ALPHA");
    UiTest_PressAlphaKeys("R");
    UiTest_Press("x^2");
    TEST_ASSERT_EQUAL_STRING("3" STO "R\n\xCF\x80R\xC2\xB2", Prgm_GetBody(0));
    assert_screen_has(":3" STO "R", "the first command, after its colon");

    UiTest_Press("2nd CLEAR");       /* QUIT, then run it */
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    UiTest_Press("PRGM 1 ENTER");
    TEST_ASSERT_EQUAL_STRING("Done", UiTest_LastResult());
    UiTest_Press("2nd (-) ENTER");   /* Ans: the program updated it (p. 8-3) */
    TEST_ASSERT_EQUAL_STRING("28.27433388", UiTest_LastResult());
}

/* 2nd ENTRY copies the Home screen's last entry into the program (p. 8-5). */
static void test_entry(void)
{
    start();
    UiTest_Press("4 * 5 ENTER");
    UiTest_Press("PRGM RIGHT 1 ENTER 2nd ENTER");
    TEST_ASSERT_EQUAL_STRING("4*5", Prgm_GetBody(0));
}

/* GRAPH and 2nd QUIT leave the edit screen; what was typed is kept. */
static void test_leaving(void)
{
    start();
    UiTest_Press("PRGM RIGHT 1 ENTER 1 + 1 GRAPH");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_GRAPH_FREE_CURSOR, UiTest_Mode(), "GRAPH from the editor");
    TEST_ASSERT_EQUAL_STRING("1+1", Prgm_GetBody(0));
    UiTest_Press("2nd CLEAR PRGM RIGHT 1 2nd CLEAR");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), "QUIT from the editor");
}

/* ---- Editing a program (p. 8-6) ---------------------------------------------- */

/* UP/DOWN to a command; RIGHT/LEFT to a symbol, typed over; INS inserts,
 * DEL deletes; CLEAR erases the command. */
static void test_editing_a_command(void)
{
    start();
    program(0, "E", "1+2\n3+4\n5+6");
    UiTest_Press("PRGM RIGHT 1");
    TEST_ASSERT_EQUAL_INT(MODE_PRGM_EDITOR, UiTest_Mode());
    UiTest_Press("DOWN RIGHT RIGHT 9");                 /* 3+4 → 3+9 */
    TEST_ASSERT_EQUAL_STRING("1+2\n3+9\n5+6", Prgm_GetBody(0));
    UiTest_Press("LEFT LEFT INS 7");                    /* 3+9 → 37+9 */
    TEST_ASSERT_EQUAL_STRING("1+2\n37+9\n5+6", Prgm_GetBody(0));
    UiTest_Press("DOWN RIGHT DEL");                     /* 5+6 → 56 */
    TEST_ASSERT_EQUAL_STRING("1+2\n37+9\n56", Prgm_GetBody(0));
    UiTest_Press("UP UP CLEAR 8");                      /* 1+2 → 8 */
    TEST_ASSERT_EQUAL_STRING("8\n37+9\n56", Prgm_GetBody(0));
}

/* INS ENTER inserts a blank command: below, at the end of a command; above,
 * at its beginning. */
static void test_inserting_a_command(void)
{
    start();
    program(0, "I", "1\n2\n3");
    UiTest_Press("PRGM RIGHT 1 RIGHT INS ENTER");   /* at the end of 1 */
    TEST_ASSERT_EQUAL_STRING_MESSAGE("1\n\n2\n3", Prgm_GetBody(0), "below, from the end");
    UiTest_Press("4");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("1\n4\n2\n3", Prgm_GetBody(0), "typed on the new line");

    program(0, "I", "1\n2\n3");
    UiTest_Press("2nd CLEAR PRGM RIGHT 1 DOWN DOWN INS ENTER");   /* at the start of 3 */
    TEST_ASSERT_EQUAL_STRING_MESSAGE("1\n2\n\n3", Prgm_GetBody(0), "above, from the start");
    UiTest_Press("5");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("1\n2\n5\n3", Prgm_GetBody(0), "typed on the new line");
}

/* CLEAR clears the command, DEL deletes the line. */
static void test_deleting_a_command(void)
{
    start();
    program(0, "D", "1\n2\n3");
    UiTest_Press("PRGM RIGHT 1 DOWN CLEAR");
    TEST_ASSERT_EQUAL_STRING("1\n\n3", Prgm_GetBody(0));
    UiTest_Press("DEL");
    TEST_ASSERT_EQUAL_STRING("1\n3", Prgm_GetBody(0));
}

/* ---- Erasing a program (p. 8-8) ---------------------------------------------- */

/* ERASE, a program: its title on top; 1 keeps it, 2 erases it, and either
 * returns to the Home screen. */
static void test_erase(void)
{
    start();
    program(0, "GONE", "1");
    program(1, "TWO", "12" STO "A");
    UiTest_Press("PRGM LEFT");
    assert_screen_has("1:Prgm1  GONE  1", "ERASE, each program's size");
    assert_screen_has("2:Prgm2  TWO  ", "ERASE, each program's size");
    assert_screen_has("3:Prgm3\n", "ERASE, an empty program has no size");
    UiTest_Press("1");
    assert_screen_has("Prgm1", "the ERASE screen");
    assert_screen_has("GONE", "the ERASE screen's title");
    assert_screen_has("1:Do not erase", "the ERASE screen");
    assert_screen_has("2:Erase", "the ERASE screen");
    UiTest_Press("1");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), "Do not erase: the Home screen");
    TEST_ASSERT_EQUAL_STRING("1", Prgm_GetBody(0));

    UiTest_Press("PRGM LEFT 1 2");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), "Erase: the Home screen");
    TEST_ASSERT_EQUAL_STRING("", Prgm_GetBody(0));
    TEST_ASSERT_EQUAL_STRING("", Prgm_GetName(0));
}

/* ---- The editor's instruction menus (p. 8-9, 8-16, 8-18) --------------------- */

/* PRGM in the editor: CTL, I/O and EXEC. An instruction is copied to the
 * cursor; EXEC copies a program's name (a subroutine call). */
static void test_instruction_menus(void)
{
    start();
    program(1, "SUB", "2" STO "B");
    UiTest_Press("PRGM RIGHT 1 ENTER PRGM");
    TEST_ASSERT_EQUAL_INT(MODE_PRGM_CTL_MENU, UiTest_Mode());
    assert_screen_has("1:Lbl", "CTL");
    assert_screen_has("7", "CTL");
    UiTest_Press("3");
    TEST_ASSERT_EQUAL_STRING("If ", Prgm_GetBody(0));

    UiTest_Press("CLEAR PRGM RIGHT");
    TEST_ASSERT_EQUAL_INT(MODE_PRGM_IO_MENU, UiTest_Mode());
    assert_screen_has("1:Disp", "I/O");
    assert_screen_has("5:ClrHome", "I/O");
    UiTest_Press("4");
    TEST_ASSERT_EQUAL_STRING("DispGraph", Prgm_GetBody(0));

    UiTest_Press("ENTER PRGM LEFT");
    TEST_ASSERT_EQUAL_INT(MODE_PRGM_EXEC_MENU, UiTest_Mode());
    assert_screen_has("2:Prgm2  SUB", "EXEC");
    UiTest_Press("2");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("DispGraph\nPrgm2", Prgm_GetBody(0), "the call is by number (p. 8-16)");
    UiTest_Press("2nd CLEAR");
    *var('B') = 0;
    UiTest_Press("PRGM 1 ENTER");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(2.0, *var('B'), "the subroutine ran");
}

/* A call names the program by number, so a new title doesn't break it; the
 * call is one symbol to DEL. The old call by title, in programs saved before
 * 2026-12-06, still runs. */
/* ENTER on a blank Home line runs the program again: the last entry is
 * Prgm1, not the program's output below it, a message or a value (p. 1-26,
 * 9-13). */
static void test_enter_runs_it_again(void)
{
    start();
    program(0, NULL, "A+1" STO "A\nDisp \"A=\"\nDisp A");
    *var('A') = 0;
    UiTest_Press("CLEAR PRGM 1 ENTER");
    TEST_ASSERT_EQUAL_DOUBLE(1, *var('A'));
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(2, *var('A'), "ENTER runs Prgm1 again");
    UiTest_Press("TRACE 2nd CLEAR ENTER");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(3, *var('A'), "and after a graph screen");
    UiTest_Press("CLEAR 2nd ENTER");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("Prgm1", ExprEditor_GetBuf(), "ENTRY recalls it too");
}

/* Input stores what is typed to its argument, a variable name (p. 8-13):
 * a RANGE variable or θ as well as a letter. */
static void test_input_any_variable(void)
{
    start();
    program(0, NULL, "Input Xmin\nInput " THETA "\nInput B");
    *var('X') = 0;
    UiTest_Press("CLEAR PRGM 1 ENTER (-) 3 ENTER 7 ENTER 2 * 4 ENTER");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(-3, Graph_GetState()->x_min, "Input Xmin");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(0, *var('X'), "not X");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(7, CalcState_Get()->vars[CALC_VAR_THETA], "Input " THETA);
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(8, *var('B'), "Input B, an expression typed");
}

static void test_call_by_number(void)
{
    start();
    program(0, NULL, "Prgm2");
    program(1, "SUB", "2" STO "B");
    Prgm_SetName(1, "RENAMED");
    *var('B') = 0;
    UiTest_Press("PRGM 1 ENTER");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(2.0, *var('B'), "Prgm2 runs, whatever its title");

    program(0, NULL, "prgmRENAMED");
    *var('B') = 0;
    UiTest_Press("CLEAR PRGM 1 ENTER");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(2.0, *var('B'), "the old prgmTITLE runs");

    program(0, NULL, "1+Prgm2");
    UiTest_Press("CLEAR PRGM RIGHT 1 RIGHT RIGHT DEL");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("1+", Prgm_GetBody(0), "Prgm2 is one symbol");
    UiTest_Press("2nd CLEAR");
}

/* MODE in the editor: NUMBER and GRAPH; a mode's name is copied, and runs. */
static void test_mode_menus(void)
{
    start();
    UiTest_Press("PRGM RIGHT 1 ENTER MODE");
    TEST_ASSERT_EQUAL_INT(MODE_PRGM_MODE_NUMBER, UiTest_Mode());
    assert_screen_has("4:Fix", "NUMBER");
    UiTest_Press("4 2 ENTER MODE RIGHT");
    TEST_ASSERT_EQUAL_INT(MODE_PRGM_MODE_GRAPH, UiTest_Mode());
    assert_screen_has("2:Param", "GRAPH");
    UiTest_Press("4");
    TEST_ASSERT_EQUAL_STRING("Fix 2\nDot", Prgm_GetBody(0));
    UiTest_Press("2nd CLEAR PRGM 1 ENTER CLEAR 1 / 3 ENTER");
    TEST_ASSERT_EQUAL_STRING(".33", UiTest_LastResult());
    TEST_ASSERT_FALSE_MESSAGE(Graph_GetState()->plot_connected, "Dot");
}

/* ---- The sample program (p. 8-14) -------------------------------------------- */

/* PrgmA RANGESAV, typed key by key: 1 saves the RANGE in A to F, 2
 * restores it. */
static void test_rangesav(void)
{
    start();
    UiTest_Press("PRGM RIGHT ALPHA MATH");   /* PrgmA */
    UiTest_PressAlphaKeys("RANGESAV");
    UiTest_Press("ENTER");
    UiTest_Press("PRGM RIGHT 1 ALPHA");
    UiTest_PressAlphaKeys("\"");
    UiTest_Press("1 2nd ALPHA");             /* A-LOCK */
    UiTest_PressAlphaKeys(" SAVE ");
    UiTest_Press("ALPHA 2 2nd ALPHA");
    UiTest_PressAlphaKeys(" RECALL\"");
    UiTest_Press("ALPHA");
    UiTest_Press("ENTER PRGM RIGHT 2 ALPHA");
    UiTest_PressAlphaKeys("Z");
    UiTest_Press("ENTER PRGM 3 ALPHA");
    UiTest_PressAlphaKeys("Z");
    UiTest_Press("2nd MATH 1 2");             /* TEST 1:= */
    UiTest_Press("ENTER PRGM 2 1 ENTER");     /* Goto 1 */
    static const char *const save[] = {"A", "B", "C", "D", "E", "F"};
    for (int i = 0; i < 6; i++) {             /* VARS RNG i STO letter */
        char keys[24];
        snprintf(keys, sizeof keys, "VARS LEFT %d STO", i + 1);
        UiTest_Press(keys);
        UiTest_PressAlphaKeys(save[i]);
        UiTest_Press("ENTER");
    }
    UiTest_Press("PRGM 7 ENTER PRGM 1 1 ENTER");   /* End, Lbl 1 */
    for (int i = 0; i < 6; i++) {
        char keys[24];
        UiTest_Press("ALPHA");
        UiTest_PressAlphaKeys(save[i]);
        snprintf(keys, sizeof keys, "STO VARS LEFT %d", i + 1);
        UiTest_Press(keys);
        UiTest_Press("ENTER");
    }
    UiTest_Press("PRGM RIGHT 4");             /* DispGraph */
    TEST_ASSERT_EQUAL_STRING("RANGESAV", Prgm_GetName(10));
    TEST_ASSERT_EQUAL_STRING("Disp \"1 SAVE 2 RECALL\"\nInput Z\nIf Z=2\nGoto 1\n"
                             "Xmin" STO "A\nXmax" STO "B\nXscl" STO "C\nYmin" STO "D\nYmax" STO "E\nYscl" STO "F\n"
                             "End\nLbl 1\n"
                             "A" STO "Xmin\nB" STO "Xmax\nC" STO "Xscl\nD" STO "Ymin\nE" STO "Ymax\nF" STO "Yscl\n"
                             "DispGraph",
                             Prgm_GetBody(10));

    UiTest_Press("2nd CLEAR");
    Graph_SetWindow(-3, 7, -1, 2, 0.5, 0.25, 1);
    UiTest_Press("PRGM ALPHA MATH ENTER 1 ENTER");   /* save */
    TEST_ASSERT_FALSE_MESSAGE(Prgm_IsRunning(), "saved, the program ended");
    UiTest_Press("CLEAR ZOOM 6 2nd CLEAR");
    TEST_ASSERT_EQUAL_DOUBLE(-10.0, Graph_GetState()->x_min);
    UiTest_Press("PRGM ALPHA MATH ENTER 2 ENTER");   /* recall */
    TEST_ASSERT_EQUAL_DOUBLE(-3.0, Graph_GetState()->x_min);
    TEST_ASSERT_EQUAL_DOUBLE(7.0, Graph_GetState()->x_max);
    TEST_ASSERT_EQUAL_DOUBLE(0.5, Graph_GetState()->x_scl);
    TEST_ASSERT_EQUAL_DOUBLE(-1.0, Graph_GetState()->y_min);
    TEST_ASSERT_EQUAL_DOUBLE(2.0, Graph_GetState()->y_max);
    TEST_ASSERT_EQUAL_DOUBLE(0.25, Graph_GetState()->y_scl);
}

/* ---- Runner ------------------------------------------------------------------- */

void setUp(void) {}
void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_menus);
    RUN_TEST(test_exec);
    RUN_TEST(test_entering);
    RUN_TEST(test_entry);
    RUN_TEST(test_leaving);
    RUN_TEST(test_editing_a_command);
    RUN_TEST(test_inserting_a_command);
    RUN_TEST(test_deleting_a_command);
    RUN_TEST(test_erase);
    RUN_TEST(test_instruction_menus);
    RUN_TEST(test_enter_runs_it_again);
    RUN_TEST(test_input_any_variable);
    RUN_TEST(test_call_by_number);
    RUN_TEST(test_mode_menus);
    RUN_TEST(test_rangesav);
    return UNITY_END();
}
