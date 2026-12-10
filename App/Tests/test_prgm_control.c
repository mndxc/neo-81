/**
 * @file    test_prgm_control.c
 * @brief   Guidebook chapter 8, the instructions, key by key on the whole
 *          calculator: the CTL instructions (p. 8-10, 8-11), the I/O
 *          instructions (p. 8-12, 8-13) and calling other programs
 *          (p. 8-16, 8-17). Each program is typed into the editor or set
 *          up as if typed, run from the Home screen, and checked on the
 *          screen. The editor and its menus are test_prgm_screens'; the
 *          executor's corner cases are test_prgm_exec's.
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
#include "ui_shared.h"

#define STO   CALC_STORE_ARROW
#define THETA "\xCE\xB8"

void setUp(void) {}
void tearDown(void) {}

static double *var(char c) { return &CalcState_Get()->vars[c - 'A']; }

static void start(void)
{
    UiTest_Start();
    for (uint8_t i = 0; i < PRGM_MAX_PROGRAMS; i++)
        Prgm_ClearSlot(i);
}

/* A program in slot @p slot, as if typed earlier. */
static void program(uint8_t slot, const char *body)
{
    Prgm_ClearSlot(slot);
    Prgm_SetBody(slot, body);
}

/* Run Prgm<n> from a blank Home line (p. 8-7). */
static void run(const char *n)
{
    char k[32];
    snprintf(k, sizeof k, "CLEAR PRGM %s ENTER", n);
    UiTest_Press(k);
}

/* A wrong entry at Input stops the program with the error, and Goto Error puts
 * the cursor on the same character as for that entry on the Home screen
 * (p. 1-27): the "(" Input adds around the entry doesn't move it. */
static void test_input_error_cursor(void)
{
    start();
    UiTest_Press("CLEAR 1 + 2 * * 3 ENTER 1");
    int home_cursor = ExprEditor_GetCursor();

    program(0, "Input A");
    run("1");
    UiTest_Press("1 + 2 * * 3 ENTER");
    TEST_ASSERT_EQUAL_INT(MODE_ERROR_SCREEN, UiTest_Mode());
    TEST_ASSERT_FALSE_MESSAGE(Prgm_IsRunning(), "the program stops");
    UiTest_Press("1");
    TEST_ASSERT_EQUAL_STRING("1+2**3", ExprEditor_GetBuf());
    TEST_ASSERT_EQUAL_INT_MESSAGE(home_cursor, ExprEditor_GetCursor(), "the cursor at the error");
}

/* A command that takes no argument, with something typed after it, is not that
 * command: the line is an ERROR 06 SYNTAX, "misplaced arguments" (p. B-4). */
static void test_no_argument_commands_take_nothing_after(void)
{
    static const char *const cmds[] = {"End", "Pause", "Stop", "ClrHome", "DispHome", "DispGraph",
                                       "Input", "Norm", "Sci", "Eng", "Float", "Rad", "Deg",
                                       "Function", "Param", "Connected", "Dot", "Sequence", "Simul",
                                       "Grid Off", "Grid On", "Rect", "Polar"};
    for (size_t i = 0; i < sizeof cmds / sizeof cmds[0]; i++) {
        start();
        char body[32];
        snprintf(body, sizeof body, "%s1", cmds[i]);
        program(0, body);
        run("1");
        TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_ERROR_SCREEN, UiTest_Mode(), cmds[i]);
        TEST_ASSERT_EQUAL_STRING_MESSAGE("ERROR 06 SYNTAX", Error_GetText(), cmds[i]);
        UiTest_Press("2");
    }
}

/* Whether any pixel of Home row @p row between x0 and x1 is lit. */
static bool ink(int row, int x0, int x1)
{
    for (int y = row * DISP_ROW_H + 2; y < (row + 1) * DISP_ROW_H; y++)
        for (int x = x0; x < x1; x++)
            if (UiTest_Pixel(x, y) != 0) return true;
    return false;
}

/* The Home row holding @p text, or -1. */
static int row_of(const char *text)
{
    for (int r = 0; r < DISP_ROW_COUNT; r++)
        if (strstr(UiTest_ScreenRow(r), text)) return r;
    return -1;
}

/* ---- Lbl and Goto (p. 8-10) -------------------------------------------------- */

/* A label is a letter, a digit or θ, typed after Lbl and Goto from the CTL
 * menu; labels are independent of the variables of the same name. */
static void test_lbl_goto(void)
{
    start();
    UiTest_Press("PRGM RIGHT 1 ENTER");
    UiTest_Press("5 STO");
    UiTest_PressAlphaKeys("A");
    UiTest_Press("ENTER PRGM 2 ALPHA");                 /* Goto A */
    UiTest_PressAlphaKeys("A");
    UiTest_Press("ENTER 1 STO");
    UiTest_PressAlphaKeys("A");
    UiTest_Press("ENTER PRGM 1 ALPHA");                 /* Lbl A */
    UiTest_PressAlphaKeys("A");
    UiTest_Press("ENTER PRGM 2 7 ENTER 2 STO");         /* Goto 7, skipped: 2→B */
    UiTest_PressAlphaKeys("B");
    UiTest_Press("ENTER PRGM 1 7 ENTER PRGM 2 ALPHA");  /* Lbl 7, Goto θ */
    UiTest_PressAlphaKeys(THETA);
    UiTest_Press("ENTER 3 STO");
    UiTest_PressAlphaKeys("C");
    UiTest_Press("ENTER PRGM 1 ALPHA");                 /* Lbl θ */
    UiTest_PressAlphaKeys(THETA);
    UiTest_Press("2nd CLEAR");
    TEST_ASSERT_EQUAL_STRING("5" STO "A\nGoto A\n1" STO "A\nLbl A\nGoto 7\n2" STO "B\nLbl 7\nGoto " THETA
                             "\n3" STO "C\nLbl " THETA,
                             Prgm_GetBody(0));
    *var('B') = 0;
    *var('C') = 0;
    run("1");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(5, *var('A'), "Goto A skipped 1" STO "A; label A isn't variable A");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(0, *var('B'), "Goto 7 skipped 2" STO "B");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(0, *var('C'), "Goto " THETA " skipped 3" STO "C");
}

/* A Goto to a label the program doesn't have: ERROR 14 (p. 8-17). */
static void test_goto_missing_label(void)
{
    start();
    program(0, "Goto Q");
    run("1");
    TEST_ASSERT_EQUAL_INT(MODE_ERROR_SCREEN, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("ERROR 14 PRGM", Error_GetText());
}

/* ---- If (p. 8-10) ------------------------------------------------------------ */

/* The book's example: If A>B, A→J, Goto Q. A>B stores A in J; otherwise
 * that command is skipped and the Goto runs either way. */
static void test_if(void)
{
    start();
    UiTest_Press("PRGM RIGHT 1 ENTER PRGM 3 ALPHA");
    UiTest_PressAlphaKeys("A");
    UiTest_Press("2nd MATH 3 ALPHA");                   /* TEST 3:> */
    UiTest_PressAlphaKeys("B");
    UiTest_Press("ENTER ALPHA");
    UiTest_PressAlphaKeys("A");
    UiTest_Press("STO");
    UiTest_PressAlphaKeys("J");
    UiTest_Press("ENTER PRGM 2 ALPHA");
    UiTest_PressAlphaKeys("Q");
    UiTest_Press("ENTER 1 STO");                        /* skipped by the Goto */
    UiTest_PressAlphaKeys("K");
    UiTest_Press("ENTER PRGM 1 ALPHA");
    UiTest_PressAlphaKeys("Q");
    UiTest_Press("2nd CLEAR");
    TEST_ASSERT_EQUAL_STRING("If A>B\nA" STO "J\nGoto Q\n1" STO "K\nLbl Q", Prgm_GetBody(0));

    *var('A') = 5, *var('B') = 3, *var('J') = 0, *var('K') = 0;
    run("1");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(5, *var('J'), "A>B: A" STO "J");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(0, *var('K'), "Goto Q");
    *var('A') = 1, *var('J') = 0;
    run("1");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(0, *var('J'), "not A>B: skipped");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(0, *var('K'), "Goto Q all the same");
}

/* ---- IS> and DS< (p. 8-11) --------------------------------------------------- */

/* A loop on IS>(: it counts A from 0 until A > 4 skips the Goto, then shows
 * A, 5. DS<( counts back from 5 until A < 2. */
static void test_is_ds_loops(void)
{
    start();
    UiTest_Press("PRGM RIGHT 1 ENTER 0 STO");
    UiTest_PressAlphaKeys("A");
    UiTest_Press("ENTER PRGM 1 1 ENTER PRGM 4 ALPHA");  /* Lbl 1, IS>( */
    UiTest_PressAlphaKeys("A");
    UiTest_Press("ALPHA . 4 ) ENTER PRGM 2 1 ENTER PRGM RIGHT 1 ALPHA");   /* Goto 1, Disp A */
    UiTest_PressAlphaKeys("A");
    UiTest_Press("2nd CLEAR");
    TEST_ASSERT_EQUAL_STRING("0" STO "A\nLbl 1\nIS>(A,4)\nGoto 1\nDisp A", Prgm_GetBody(0));
    run("1");
    TEST_ASSERT_EQUAL_DOUBLE(5, *var('A'));
    TEST_ASSERT_TRUE_MESSAGE(row_of("5") >= 0, "Disp A shows 5");

    program(1, "5" STO "A\nLbl 1\nDS<(A,2)\nGoto 1\nDisp A");
    run("2");
    TEST_ASSERT_EQUAL_DOUBLE(1, *var('A'));
}

/* ---- Pause (p. 8-11, 8-12) --------------------------------------------------- */

/* Pause holds the program, its output on the screen, until ENTER. */
static void test_pause(void)
{
    start();
    program(0, "Disp 11\nPause\nDisp 22");
    run("1");
    TEST_ASSERT_TRUE_MESSAGE(Prgm_IsRunning(), "paused");
    TEST_ASSERT_TRUE_MESSAGE(row_of("11") >= 0, "the output so far");
    TEST_ASSERT_TRUE_MESSAGE(row_of("22") < 0, "nothing after Pause yet");
    UiTest_Press("5");
    TEST_ASSERT_TRUE_MESSAGE(Prgm_IsRunning(), "a digit doesn't resume it");
    UiTest_Press("ENTER");
    TEST_ASSERT_FALSE_MESSAGE(Prgm_IsRunning(), "ENTER resumes it");
    TEST_ASSERT_TRUE_MESSAGE(row_of("22") >= 0, "the rest ran");
}

/* ---- End and Stop (p. 8-11) -------------------------------------------------- */

/* End in a called program returns to the caller; End in the program run
 * ends it. Stop, even in a called program, ends it all. */
static void test_end_and_stop(void)
{
    start();
    program(0, "Prgm2\n1" STO "B\nEnd\n2" STO "C");
    program(1, "3" STO "A\nEnd\n4" STO "A");
    *var('A') = *var('B') = *var('C') = 0;
    run("1");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(3, *var('A'), "End returned from Prgm2");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(1, *var('B'), "back in Prgm1");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(0, *var('C'), "End ended Prgm1");

    program(1, "3" STO "A\nStop\n4" STO "A");
    *var('A') = *var('B') = 0;
    run("1");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), "Stop: the Home screen");
    TEST_ASSERT_FALSE(Prgm_IsRunning());
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(3, *var('A'), "Stop in Prgm2");
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(0, *var('B'), "Prgm1 doesn't go on");
}

/* ---- Disp (p. 8-12) ---------------------------------------------------------- */

/* The book's example typed key by key: Disp "K=", Disp K, Pause. The text
 * starts on the left, the value is on the right; Pause holds the screen. */
static void test_disp_example(void)
{
    start();
    UiTest_Press("PRGM RIGHT 1 ENTER");
    UiTest_Press("PRGM RIGHT 1");                       /* 1: Disp */
    UiTest_Press("ALPHA");
    UiTest_PressAlphaKeys("\"");
    UiTest_Press("ALPHA");
    UiTest_PressAlphaKeys("K");                         /* 2: "K */
    UiTest_Press("2nd MATH 1 ALPHA");                   /* 3: = */
    UiTest_PressAlphaKeys("\"");
    UiTest_Press("ENTER PRGM RIGHT 1 ALPHA");           /* 4, 5: Disp K */
    UiTest_PressAlphaKeys("K");
    UiTest_Press("ENTER PRGM 6 ENTER");                 /* 6: Pause */
    UiTest_Press("2nd CLEAR");
    TEST_ASSERT_EQUAL_STRING("Disp \"K=\"\nDisp K\nPause\n", Prgm_GetBody(0));

    *var('K') = 7;
    UiTest_Press("CLEAR");
    run("1");
    TEST_ASSERT_TRUE_MESSAGE(Prgm_IsRunning(), "Pause holds the screen");
    int text = row_of("K=");
    TEST_ASSERT_TRUE_MESSAGE(text >= 0, "K= shown");
    TEST_ASSERT_EQUAL_INT_MESSAGE(row_of("Prgm1") + 1, text, "on the line below Prgm1");
    TEST_ASSERT_TRUE_MESSAGE(ink(text, 0, 40), "the text on the left");
    TEST_ASSERT_FALSE_MESSAGE(ink(text, 160, DISPLAY_W), "nothing on its right");
    int value = text + 1;
    TEST_ASSERT_TRUE_MESSAGE(strstr(UiTest_ScreenRow(value), "7") != NULL, "K's value below");
    TEST_ASSERT_FALSE_MESSAGE(ink(value, 0, 160), "the value not on the left");
    TEST_ASSERT_TRUE_MESSAGE(ink(value, 280, DISPLAY_W), "the value on the right");
    UiTest_Press("ENTER");
    TEST_ASSERT_FALSE(Prgm_IsRunning());
}

/* A message longer than a line wraps to the next (p. 8-12); space and ?
 * can be in it. (A program line holds 47 characters, DEVIATIONS.) The
 * next output goes on the line after the message. */
static void test_disp_wraps(void)
{
    static const char msg[] = "THE QUICK BROWN FOX JUMPS OVER A DOG?";
    start();
    program(0, "Disp \"THE QUICK BROWN FOX JUMPS OVER A DOG?\"\nDisp 8\nPause");
    run("1");
    int r = row_of("THE QUICK");
    TEST_ASSERT_EQUAL_INT_MESSAGE(row_of("Prgm1") + 1, r, "the message starts the line below Prgm1");
    char joined[96];
    snprintf(joined, sizeof joined, "%s%s", UiTest_ScreenRow(r), UiTest_ScreenRow(r + 1));
    TEST_ASSERT_TRUE_MESSAGE(strlen(UiTest_ScreenRow(r)) < sizeof msg - 1, "it doesn't fit one line");
    TEST_ASSERT_EQUAL_STRING_MESSAGE(msg, joined, "the rest on the next line, nothing lost");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("8", UiTest_ScreenRow(r + 2), "Disp 8 right after it");
    UiTest_Press("ENTER");
}

/* ---- Input (p. 8-13) --------------------------------------------------------- */

/* Input with a variable: a ? prompt, the value typed and ENTER. */
static void test_input_prompt(void)
{
    start();
    program(0, "Disp \"N\"\nInput N\nDisp N*2");
    run("1");
    TEST_ASSERT_TRUE(Prgm_IsRunning());
    TEST_ASSERT_TRUE_MESSAGE(row_of("?") >= 0, "the ? prompt");
    UiTest_Press("2 1 ENTER");
    TEST_ASSERT_FALSE(Prgm_IsRunning());
    TEST_ASSERT_EQUAL_DOUBLE(21, *var('N'));
    TEST_ASSERT_TRUE_MESSAGE(row_of("42") >= 0, "the program went on");
}

/* Input with no argument shows the graph with the free cursor; the arrows
 * move it and update X and Y (R and θ in Polar); ENTER resumes. */
static void test_input_graph(void)
{
    start();
    UiTest_Press("PRGM RIGHT 1 ENTER PRGM RIGHT 2 ENTER");   /* I/O 2: Input */
    UiTest_Press("X|T STO");
    UiTest_PressAlphaKeys("A");
    UiTest_Press("ENTER ALPHA");
    UiTest_PressAlphaKeys("Y");
    UiTest_Press("STO");
    UiTest_PressAlphaKeys("B");
    UiTest_Press("2nd CLEAR");
    TEST_ASSERT_EQUAL_STRING("Input \nX" STO "A\nY" STO "B", Prgm_GetBody(0));
    *var('A') = *var('B') = 99;
    run("1");
    TEST_ASSERT_TRUE_MESSAGE(Graph_IsVisible(), "the graph");
    TEST_ASSERT_TRUE_MESSAGE(Prgm_IsRunning(), "the program waits");
    UiTest_Press("RIGHT RIGHT RIGHT UP UP");
    double x = *var('X'), y = *var('Y');
    TEST_ASSERT_TRUE_MESSAGE(x > 0 && y > 0, "the cursor moved X and Y");
    UiTest_Press("ENTER");
    TEST_ASSERT_FALSE(Prgm_IsRunning());
    TEST_ASSERT_EQUAL_DOUBLE(x, *var('A'));
    TEST_ASSERT_EQUAL_DOUBLE(y, *var('B'));

    /* The same, its space deleted: Input with no argument all the same. */
    program(0, "Polar\nInput\nR" STO "A\n" THETA STO "B\nRect");
    *var('A') = *var('B') = 0;
    run("1");
    TEST_ASSERT_TRUE_MESSAGE(Graph_IsVisible(), "bare Input: the graph, no error");
    UiTest_Press("RIGHT RIGHT UP UP UP UP ENTER");
    TEST_ASSERT_FALSE(Prgm_IsRunning());
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    TEST_ASSERT_TRUE_MESSAGE(*var('A') > 0, "R");
    TEST_ASSERT_TRUE_MESSAGE(*var('B') > 0 && *var('B') < 1.6, THETA ", in the first quadrant");
}

/* ---- DispHome, DispGraph, ClrHome (p. 8-13) ---------------------------------- */

/* DispGraph shows the graph with no cursor; Pause holds it, ENTER goes
 * on; DispHome shows the Home screen again. */
static void test_dispgraph_disphome(void)
{
    start();
    program(0, "Disp 33\nDispGraph\nPause\nDispHome\nPause");
    run("1");
    TEST_ASSERT_TRUE(Prgm_IsRunning());
    TEST_ASSERT_TRUE_MESSAGE(Graph_IsVisible(), "DispGraph: the graph");
    TEST_ASSERT_NOT_EQUAL_INT_MESSAGE(MODE_GRAPH_FREE_CURSOR, UiTest_Mode(), "no cursor on it");
    TEST_ASSERT_NOT_EQUAL_INT_MESSAGE(MODE_GRAPH_TRACE, UiTest_Mode(), "no cursor on it");
    UiTest_Press("ENTER");
    TEST_ASSERT_TRUE(Prgm_IsRunning());
    TEST_ASSERT_FALSE_MESSAGE(Graph_IsVisible(), "DispHome: the Home screen");
    TEST_ASSERT_TRUE_MESSAGE(row_of("33") >= 0, "with what was on it");
    UiTest_Press("ENTER");
    TEST_ASSERT_FALSE(Prgm_IsRunning());
}

/* ClrHome clears the Home screen: what was displayed before it is gone. */
static void test_clrhome(void)
{
    start();
    UiTest_Press("1 2 3 4 ENTER");
    program(0, "Disp 55\nClrHome\nDisp 66");
    run("1");
    TEST_ASSERT_TRUE_MESSAGE(row_of("1234") < 0, "the earlier entry is gone");
    TEST_ASSERT_TRUE_MESSAGE(row_of("55") < 0, "Disp 55 is gone");
    TEST_ASSERT_TRUE_MESSAGE(row_of("66") >= 0, "Disp 66 after it shows");
}

/* ---- Calling other programs (p. 8-16, 8-17) ---------------------------------- */

/* Variables are global: a value stored in the called program is the
 * caller's. Labels are local: the called program's Goto can't reach the
 * caller's label (ERROR 14), and the caller's Goto finds its own label,
 * not one of the same name in the called program. */
static void test_calling(void)
{
    start();
    program(0, "Prgm2\nDisp B*10");
    program(1, "4" STO "B");
    run("1");
    TEST_ASSERT_TRUE_MESSAGE(row_of("40") >= 0, "B from Prgm2, read in Prgm1");

    program(0, "Prgm2\nLbl Q");
    program(1, "Goto Q");
    run("1");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_ERROR_SCREEN, UiTest_Mode(), "Prgm2 can't see Prgm1's Lbl Q");
    TEST_ASSERT_EQUAL_STRING("ERROR 14 PRGM", Error_GetText());
    UiTest_Press("2");

    program(0, "Prgm2\nGoto Q\n1" STO "C\nLbl Q\n2" STO "D");
    program(1, "Lbl Q\n5" STO "C");
    *var('C') = *var('D') = 0;
    run("1");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    TEST_ASSERT_EQUAL_DOUBLE_MESSAGE(5, *var('C'), "Prgm1's Goto Q went to its own label");
    TEST_ASSERT_EQUAL_DOUBLE(2, *var('D'));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_lbl_goto);
    RUN_TEST(test_goto_missing_label);
    RUN_TEST(test_if);
    RUN_TEST(test_is_ds_loops);
    RUN_TEST(test_pause);
    RUN_TEST(test_end_and_stop);
    RUN_TEST(test_disp_example);
    RUN_TEST(test_disp_wraps);
    RUN_TEST(test_input_prompt);
    RUN_TEST(test_input_graph);
    RUN_TEST(test_dispgraph_disphome);
    RUN_TEST(test_clrhome);
    RUN_TEST(test_calling);
    RUN_TEST(test_input_error_cursor);
    RUN_TEST(test_no_argument_commands_take_nothing_after);
    return UNITY_END();
}
