/**
 * @file    test_operating.c
 * @brief   Guidebook chapter 1, "Operating the TI-81", key by key on the
 *          whole calculator: 2nd, ALPHA and alpha-lock (p. 1-3), EOS
 *          (p. 1-8, 1-9), entering and continuing expressions (p. 1-10,
 *          1-11), MODE (p. 1-14 to 1-16), scientific notation (p. 1-17),
 *          menus (p. 1-18, 1-19), storing (p. 1-20, 1-21), Last Answer
 *          (p. 1-22), Last Entry (p. 1-23), CLEAR (p. 1-24), leaving a
 *          screen (p. 1-25), errors (p. 1-26, 1-27) and RESET (p. 1-28).
 *          The editing keys are test_editors'; off and APD test_power_off's;
 *          contrast (brightness here) test_brightness's.
 */

#include "unity.h"
#include "graph.h"
#include <stdio.h>
#include <string.h>
#include "ui_test.h"
#include "calc_state.h"
#include "calc_store.h"
#include "calc_engine.h"
#include "expr_editor.h"
#include "ui_error.h"
#include "ui_reset.h"
#include "ui_palette.h"
#include "prgm_exec.h"
#include "lvgl.h"

#define STO        CALC_STORE_ARROW
#define SQRT       "\xE2\x88\x9A"
#define PI         "\xCF\x80"
#define DOWN_ARROW "\xE2\x86\x93"

static double *var(char c) { return &CalcState_Get()->vars[c - 'A']; }

void setUp(void) {}
void tearDown(void) {}

static bool screen_has(const char *text) { return strstr(UiTest_ScreenText(), text) != NULL; }

static void assert_screen_has(const char *text, const char *what)
{
    char msg[160];
    snprintf(msg, sizeof msg, "%s: \"%s\" on the screen", what, text);
    TEST_ASSERT_TRUE_MESSAGE(screen_has(text), msg);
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

/* @p keys on a blank Home line leave @p typed on it. */
static void typed(const char *keys, const char *text)
{
    UiTest_Press("CLEAR");
    UiTest_Press(keys);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(text, ExprEditor_GetBuf(), keys);
}

/* The Home screen shows @p line on one of its rows. */
static void assert_row_shown(const char *line)
{
    for (int row = 0; row < 8; row++)
        if (strcmp(UiTest_ScreenRow(row), line) == 0) return;
    char msg[96];
    snprintf(msg, sizeof msg, "\"%s\" on the Home screen", line);
    TEST_FAIL_MESSAGE(msg);
}

/* ---- The Second and Alpha keys (p. 1-3) --------------------------------------- */

static void test_second_and_alpha(void)
{
    UiTest_Start();
    /* "You can cancel second by pressing [2nd] again." */
    home("4 2nd 2nd x^2", "16");
    /* "You can cancel alpha by pressing [ALPHA] again." */
    typed("ALPHA ALPHA 5", "5");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());

    /* Alpha-lock: every key is a letter until ALPHA cancels it. */
    typed("2nd ALPHA MATH MATRX PRGM", "ABC");
    TEST_ASSERT_EQUAL_INT(MODE_ALPHA_LOCK, UiTest_Mode());
    UiTest_Press("ALPHA 5");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("ABC5", ExprEditor_GetBuf());
}

/* ---- The busy indicator (p. 1-6) --------------------------------------------- */

/* A pixel inside the box in the upper right. */
#define BUSY_X 312
#define BUSY_Y 8

static uint16_t busy_color(void) { return lv_color_to_u16(lv_color_hex(COLOR_AMBER)); }

/* @p keys show the busy box while they work, and it is gone after. */
static void assert_busy_during(const char *keys)
{
    UiTest_WatchPixel(BUSY_X, BUSY_Y, busy_color());
    UiTest_Press(keys);
    TEST_ASSERT_TRUE_MESSAGE(UiTest_WatchSeen(), keys);
    TEST_ASSERT_NOT_EQUAL_MESSAGE(busy_color(), UiTest_Pixel(BUSY_X, BUSY_Y), keys);
}

static void test_busy_indicator(void)
{
    UiTest_Start();
    /* Typing isn't calculating. */
    UiTest_WatchPixel(BUSY_X, BUSY_Y, busy_color());
    UiTest_Press("1 + 1");
    TEST_ASSERT_FALSE_MESSAGE(UiTest_WatchSeen(), "typing");

    assert_busy_during("ENTER");
    assert_busy_during("Y= X|T GRAPH");          /* over the graph too */
    UiTest_Press("2nd CLEAR");

    /* A program: on while it runs, off while it waits at Input. */
    Prgm_ClearSlot(0);
    Prgm_SetBody(0, "1" STO "A\nInput B\nA+B" STO "C");
    UiTest_WatchPixel(BUSY_X, BUSY_Y, busy_color());
    UiTest_Press("CLEAR PRGM 1 ENTER");
    TEST_ASSERT_TRUE_MESSAGE(Prgm_IsWaitingInput(), "at Input");
    TEST_ASSERT_TRUE_MESSAGE(UiTest_WatchSeen(), "while the program ran");
    TEST_ASSERT_NOT_EQUAL_MESSAGE(busy_color(), UiTest_Pixel(BUSY_X, BUSY_Y), "waiting at Input");
    assert_busy_during("2 ENTER");
    TEST_ASSERT_EQUAL_DOUBLE(3.0, *var('C'));
    TEST_ASSERT_FALSE(Prgm_IsRunning());
}

/* ---- The Equation Operating System (p. 1-8, 1-9) ------------------------------ */

static void test_eos(void)
{
    UiTest_Start();
    /* Negation is below squaring: -9² is -81; (-9)² is 81 (p. 1-9). */
    home("(-) 9 x^2", CALC_SYM_NEG "81");
    home("( (-) 9 ) x^2", "81");
    /* Implied multiplication (p. 1-9). */
    home("( 1 + 2 ) 4", "12");
    home("5 ( 1 + 2 )", "15");
    home("( 2 * 5 ) ( 7 - 4 )", "30");
    home("2 2nd ^", "6.283185307");
    UiTest_Press("2 STO MATH ENTER");             /* 2 → A */
    UiTest_Press("3 STO MATRX ENTER");            /* 3 → B */
    home("ALPHA MATH ALPHA MATRX", "6");          /* AB */
    /* Close parentheses at the end may be left off (p. 1-9). */
    home("( 1 + 2", "3");
    home("2 ( 3 ( 1 + 1", "12");
    /* ENTER completes the expression wherever the cursor is (p. 1-8). */
    home("1 + 2 LEFT LEFT", "3");
    /* Within a group, left to right (p. 1-8). */
    home("8 / 4 / 2", "1");
    home("2 ^ 3 ^ 2", "64");
}

/* [(-)] and [-] type different signs: "[-] for a negative number" and
 * "[(-)] following a number" are ERROR 06 SYNTAX (p. 1-9). */
static void syntax_error(const char *keys)
{
    UiTest_Press("CLEAR");
    UiTest_Press(keys);
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_ERROR_SCREEN, UiTest_Mode(), keys);
    assert_screen_has("ERROR 06 SYNTAX", keys);
    UiTest_Press("2");   /* Quit */
}

static void test_two_minus_signs(void)
{
    UiTest_Start();
    typed("(-) 7 - 2", CALC_SYM_NEG "7-2");
    syntax_error("9 * - 7");
    syntax_error("9 (-) 7");
    syntax_error("2 ( - 3 )");
    home("9 * (-) 7", CALC_SYM_NEG "63");
    home("9 - 7", "2");
    home("1 EE (-) 2", ".01");
}

/* ---- Entering and continuing expressions (p. 1-10, 1-11) ---------------------- */

static void test_entering_and_continuing(void)
{
    UiTest_Start();
    /* p. 1-10, step by step. */
    UiTest_Press("3 . 7 6 /");
    TEST_ASSERT_EQUAL_STRING("3.76/", ExprEditor_GetBuf());
    UiTest_Press("( (-) 7 . 9 + 2nd x^2 5 )");
    TEST_ASSERT_EQUAL_STRING("3.76/(" CALC_SYM_NEG "7.9+" SQRT "5)", ExprEditor_GetBuf());
    UiTest_Press("+ 2 LOG 4 5 ENTER");
    TEST_ASSERT_EQUAL_STRING("2.642575252", UiTest_LastResult());

    /* p. 1-11: an operation key first inserts Ans. */
    UiTest_Press("x^2");
    TEST_ASSERT_EQUAL_STRING(CALC_SYM_ANS CALC_SYM_SQUARE, ExprEditor_GetBuf());
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_STRING("6.983203964", UiTest_LastResult());
    assert_row_shown(CALC_SYM_ANS CALC_SYM_SQUARE);
}

/* ---- MODE (p. 1-14 to 1-16) ---------------------------------------------------- */

static void test_mode_screen(void)
{
    UiTest_Start();
    UiTest_Press("MODE");
    TEST_ASSERT_EQUAL_INT(MODE_MODE_SCREEN, UiTest_Mode());
    static const char *const rows[] = {"Norm", "Sci", "Eng", "Float", "Rad", "Deg",
                                       "Function", "Param", "Connected", "Dot",
                                       "Sequence", "Simul", "Grid Off", "Grid On",
                                       "Rect", "Polar"};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++)
        assert_screen_has(rows[i], "MODE (p. 1-14)");

    /* DOWN to the row, RIGHT to the setting, ENTER selects it. */
    UiTest_Press("DOWN DOWN RIGHT ENTER");
    TEST_ASSERT_TRUE_MESSAGE(CalcState_Get()->degrees, "Deg selected");
    /* Another screen's key leaves MODE (p. 1-14). */
    UiTest_Press("Y=");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_YEQ, UiTest_Mode());
    UiTest_Press("2nd CLEAR");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    home("SIN 3 0", ".5");

    /* Moving without ENTER selects nothing. */
    UiTest_Press("MODE DOWN DOWN LEFT 2nd CLEAR");
    TEST_ASSERT_TRUE_MESSAGE(CalcState_Get()->degrees, "Deg still, without ENTER");
}

/* Notation and decimals change only how a result is shown (p. 1-15). */
static void test_notation_and_decimals(void)
{
    UiTest_Start();
    home("1 2 3 4 5 . 6 7", "12345.67");
    /* Normal switches to scientific below .001 (p. 1-15, Note). */
    home(". 0 0 0 1 2", "1.2E" CALC_SYM_NEG "4");
    home(". 0 0 1 2", ".0012");

    UiTest_Press("MODE RIGHT ENTER 2nd CLEAR");                /* Sci */
    home("1 2 3 4 5 . 6 7", "1.234567E4");
    UiTest_Press("MODE RIGHT RIGHT ENTER 2nd CLEAR");          /* Eng */
    home("1 2 3 4 5 . 6 7", "12.34567E3");
    UiTest_Press("MODE LEFT LEFT ENTER 2nd CLEAR");            /* Norm */

    /* Fix 2: two decimal places (p. 1-15). */
    UiTest_Press("MODE DOWN RIGHT RIGHT RIGHT ENTER 2nd CLEAR");
    TEST_ASSERT_EQUAL_INT(3, CalcState_Get()->decimal_mode);
    home("1 / 3", ".33");
    home("2", "2.00");
    UiTest_Press("MODE DOWN LEFT LEFT LEFT ENTER 2nd CLEAR");  /* Float */
    home("1 / 3", ".3333333333");
}

/* ---- Scientific notation (p. 1-17) --------------------------------------------- */

static void test_scientific_entry(void)
{
    UiTest_Start();
    typed("(-) . 1 2 3 4", CALC_SYM_NEG ".1234");
    UiTest_Press("EE (-) 5");
    TEST_ASSERT_EQUAL_STRING(CALC_SYM_NEG ".1234" CALC_SYM_EE CALC_SYM_NEG "5", ExprEditor_GetBuf());
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_STRING(CALC_SYM_NEG "1.234E" CALC_SYM_NEG "6", UiTest_LastResult());
    /* An exponent entry doesn't change the notation of results. */
    home("1 EE 3", "1000");
}

/* ---- Menus (p. 1-18, 1-19, 1-24, 1-25) ----------------------------------------- */

static void test_menus(void)
{
    UiTest_Start();
    /* The p. 1-19 example, by number (the item is ³√( as in the MATH
     * menu of p. 2-3; its parenthesis closes itself). */
    UiTest_Press("6 MATH 4");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("6" CALC_SYM_CBRT "(", ExprEditor_GetBuf());
    UiTest_Press("2 7 ENTER");
    TEST_ASSERT_EQUAL_STRING("18", UiTest_LastResult());
    /* And with DOWN and ENTER. */
    home("6 MATH DOWN DOWN DOWN ENTER 2 7", "18");

    /* More than seven items: an arrow takes the colon's place (p. 1-19). */
    UiTest_Press("CLEAR MATH");
    assert_screen_has(DOWN_ARROW, "the MATH menu's last line");

    /* A menu key shows another menu; QUIT goes Home; CLEAR goes back where
     * you were (p. 1-18). */
    UiTest_Press("VARS");
    TEST_ASSERT_EQUAL_INT(MODE_VARS_MENU, UiTest_Mode());
    UiTest_Press("2nd CLEAR");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    UiTest_Press("Y= MATH");
    TEST_ASSERT_EQUAL_INT(MODE_MATH_MENU, UiTest_Mode());
    UiTest_Press("CLEAR");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_YEQ, UiTest_Mode());
    /* Another screen's key leaves a menu (p. 1-25: [MATH] or [RANGE]). */
    UiTest_Press("MATH RANGE");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_RANGE, UiTest_Mode());
    UiTest_Press("2nd CLEAR");
    UiTest_Press("2nd MATH CLEAR");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), "TEST, CLEAR");
    UiTest_Press("2nd MATRX 2nd CLEAR");
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), "STAT, QUIT");
}

/* Edit screens are left by QUIT or another edit screen's key (p. 1-25). */
static void test_leaving_edit_screens(void)
{
    static const struct {
        const char *keys;
        CalcMode_t  mode;
    } screens[] = {
        {"Y=", MODE_GRAPH_YEQ},
        {"RANGE", MODE_GRAPH_RANGE},
        {"ZOOM 4", MODE_GRAPH_ZOOM_FACTORS},
        {"MODE", MODE_MODE_SCREEN},
        {"2nd MATRX LEFT 1", MODE_STAT_EDIT},
        {"MATRX RIGHT 1", MODE_MATRIX_EDIT},
    };
    const size_t n = sizeof screens / sizeof screens[0];
    UiTest_Start();
    for (size_t i = 0; i < n; i++) {
        for (size_t j = 0; j < n; j++) {
            if (i == j) continue;
            char msg[80];
            snprintf(msg, sizeof msg, "%s, then %s", screens[i].keys, screens[j].keys);
            UiTest_Press("2nd CLEAR");
            UiTest_Press(screens[i].keys);
            TEST_ASSERT_EQUAL_INT_MESSAGE(screens[i].mode, UiTest_Mode(), msg);
            UiTest_Press(screens[j].keys);
            TEST_ASSERT_EQUAL_INT_MESSAGE(screens[j].mode, UiTest_Mode(), msg);
        }
        UiTest_Press("2nd CLEAR");
        TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), screens[i].keys);
    }

    /* From the parametric Y= screen too, and its menus' CLEAR comes back. */
    UiTest_Press("MODE DOWN DOWN DOWN RIGHT ENTER Y=");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_PARAM_YEQ, UiTest_Mode());
    UiTest_Press("2nd MATRX LEFT 1");
    TEST_ASSERT_EQUAL_INT(MODE_STAT_EDIT, UiTest_Mode());
    UiTest_Press("Y= MATRX");
    TEST_ASSERT_EQUAL_INT(MODE_MATRIX_MENU, UiTest_Mode());
    UiTest_Press("CLEAR");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_PARAM_YEQ, UiTest_Mode());
}

/* ---- Storing and recalling (p. 1-20, 1-21) ------------------------------------- */

static void test_storing(void)
{
    UiTest_Start();
    typed("1 0 + 2 5 STO (", "10+25" STO "K");     /* no ALPHA after STO */
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_DOUBLE(35.0, *var('K'));
    typed("7 5 / ALPHA (", "75/K");
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_STRING("2.142857143", UiTest_LastResult());
    /* A variable alone shows its value (p. 1-21). */
    home("ALPHA (", "35");
    /* X|T types X in Function mode (p. 1-21). */
    typed("X|T", "X");
}

/* ---- Last Answer (p. 1-22) ----------------------------------------------------- */

static void test_last_answer(void)
{
    UiTest_Start();
    home("(-) 7 . 9 + 2nd x^2 5", CALC_SYM_NEG "5.663932023");
    typed("3 . 7 6 / 2nd (-)", "3.76/" CALC_SYM_ANS);
    UiTest_Press("+ 2 LOG 4 5 ENTER");
    TEST_ASSERT_EQUAL_STRING("2.642575252", UiTest_LastResult());
    /* A store updates Ans too: it's an expression evaluated. */
    home("4 STO MATH", "4");
    home("2nd (-) + 1", "5");
    /* An error leaves Ans as it was. */
    UiTest_Press("CLEAR 1 / 0 ENTER 2");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    home("2nd (-)", "5");
}

/* ---- Last Entry (p. 1-23) ------------------------------------------------------ */

static void test_last_entry(void)
{
    UiTest_Start();
    /* The trial-and-error example, step by step. */
    typed("2nd ^ 8 x^2", PI "8" CALC_SYM_SQUARE);
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_STRING("201.0619298", UiTest_LastResult());
    UiTest_Press("2nd ENTER");
    TEST_ASSERT_EQUAL_STRING(PI "8" CALC_SYM_SQUARE, ExprEditor_GetBuf());
    UiTest_Press("LEFT LEFT 7");
    TEST_ASSERT_EQUAL_STRING(PI "7" CALC_SYM_SQUARE, ExprEditor_GetBuf());
    UiTest_Press("INS . 9 5");
    TEST_ASSERT_EQUAL_STRING(PI "7.95" CALC_SYM_SQUARE, ExprEditor_GetBuf());
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_STRING("198.5565097", UiTest_LastResult());

    /* ENTRY overwrites what has been typed since (p. 1-23). */
    UiTest_Press("5 + 2nd ENTER");
    TEST_ASSERT_EQUAL_STRING(PI "7.95" CALC_SYM_SQUARE, ExprEditor_GetBuf());
    /* UP, before any other key, recalls it too. */
    UiTest_Press("CLEAR 2 + 3 ENTER UP");
    TEST_ASSERT_EQUAL_STRING("2+3", ExprEditor_GetBuf());
    /* ENTER on a blank line runs Last Entry again. */
    UiTest_Press("CLEAR 1 STO MATH ENTER");      /* A = 1 */
    UiTest_Press("ALPHA MATH + 1 STO MATH ENTER");
    UiTest_Press("ENTER ENTER");
    TEST_ASSERT_EQUAL_DOUBLE(4.0, *var('A'));
    TEST_ASSERT_EQUAL_STRING("4", UiTest_LastResult());
    /* An entry that fails is not Last Entry. */
    UiTest_Press("CLEAR 1 / 0 ENTER 2");
    UiTest_Press("2nd ENTER");
    TEST_ASSERT_EQUAL_STRING("A+1" STO "A", ExprEditor_GetBuf());
}

/* A recalled entry, once ENTER has run it, is finished with: DOWN on the new
 * line then leaves what is typed alone (p. 1-23). Checked after an
 * instruction (ClrStat, Done) and after Goto Error from a failed recall. */
static void test_recall_ends_after_enter(void)
{
    UiTest_Start();
    UiTest_Press("2nd MATRX LEFT 2 ENTER UP ENTER");   /* ClrStat, recalled and run again */
    TEST_ASSERT_EQUAL_STRING("Done", UiTest_LastResult());
    UiTest_Press("5 DOWN");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("5", ExprEditor_GetBuf(), "after an instruction");

    /* A recalled instruction that now fails: Hist with 200 bars (ERROR 16, p. B-6) */
    Graph_SetWindow(-10, 10, -10, 10, 1, 1, 1);
    UiTest_Press("CLEAR 2nd MATRX RIGHT 1 ENTER CLEAR");   /* Hist: the graph, then home */
    Graph_SetWindow(-10, 10, -10, 10, 0.1, 1, 1);
    UiTest_Press("UP ENTER");
    TEST_ASSERT_EQUAL_INT(MODE_ERROR_SCREEN, UiTest_Mode());
    UiTest_Press("2 5 DOWN");                              /* Quit, type 5 */
    TEST_ASSERT_EQUAL_STRING_MESSAGE("5", ExprEditor_GetBuf(), "after a failed instruction");
    Graph_SetWindow(-10, 10, -10, 10, 1, 1, 1);

    UiTest_Press("CLEAR 2 + 3 ENTER UP + ENTER");      /* 2+3+: a syntax error */
    TEST_ASSERT_EQUAL_INT(MODE_ERROR_SCREEN, UiTest_Mode());
    UiTest_Press("1 DOWN");                            /* Goto Error */
    TEST_ASSERT_EQUAL_STRING_MESSAGE("2+3+", ExprEditor_GetBuf(), "after Goto Error");
}

/* ---- CLEAR (p. 1-24) ----------------------------------------------------------- */

static void test_clear(void)
{
    UiTest_Start();
    UiTest_Press("1 ENTER 2 ENTER 3");
    UiTest_Press("CLEAR");
    TEST_ASSERT_EQUAL_STRING("", ExprEditor_GetBuf());
    TEST_ASSERT_EQUAL_STRING("", UiTest_LastResult());
    for (int row = 1; row < 8; row++)
        TEST_ASSERT_EQUAL_STRING_MESSAGE("", UiTest_ScreenRow(row), "the Home screen is cleared");
}

/* ---- Errors (p. 1-26, 1-27) ---------------------------------------------------- */

static void test_errors(void)
{
    UiTest_Start();
    UiTest_Press("1 + 2 * * 3 ENTER");
    TEST_ASSERT_EQUAL_INT(MODE_ERROR_SCREEN, UiTest_Mode());
    assert_screen_has("ERROR 06 SYNTAX", "the error's number and type");
    assert_screen_has("1:Goto Error", "the error menu");
    assert_screen_has("2:Quit", "the error menu");
    /* Goto Error: the cursor at the error, the expression to edit; ENTER
     * evaluates the corrected one (p. 1-27). */
    UiTest_Press("1");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    TEST_ASSERT_EQUAL_STRING("1+2**3", ExprEditor_GetBuf());
    TEST_ASSERT_EQUAL_INT(4, ExprEditor_GetCursor());
    UiTest_Press("DEL ENTER");
    TEST_ASSERT_EQUAL_STRING("7", UiTest_LastResult());

    /* Quit and CLEAR go to the Home screen (p. 1-26). */
    static const char *const leave[] = {"2", "CLEAR"};
    for (int i = 0; i < 2; i++) {
        UiTest_Press("CLEAR Y= 2nd CLEAR 1 / 0 ENTER");
        TEST_ASSERT_EQUAL_INT(MODE_ERROR_SCREEN, UiTest_Mode());
        TEST_ASSERT_TRUE_MESSAGE(Error_IsVisible(), "the error screen shows");
        UiTest_Press(leave[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), leave[i]);
        TEST_ASSERT_FALSE_MESSAGE(Error_IsVisible(), leave[i]);
    }
}

/* ---- RESET (p. 1-28) ----------------------------------------------------------- */

static void test_reset(void)
{
    UiTest_Start();
    /* 1:No goes back to the screen you were on. */
    UiTest_Press("Y= 2nd +");
    TEST_ASSERT_EQUAL_INT(MODE_RESET_CONFIRM, UiTest_Mode());
    assert_screen_has("1:No", "the RESET menu");
    assert_screen_has("2:Reset", "the RESET menu");
    UiTest_Press("1");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_YEQ, UiTest_Mode());
    TEST_ASSERT_FALSE(Reset_IsVisible());
    UiTest_Press("RANGE 2nd + 1");
    TEST_ASSERT_EQUAL_INT(MODE_GRAPH_RANGE, UiTest_Mode());
    UiTest_Press("MODE 2nd + 1");
    TEST_ASSERT_EQUAL_INT(MODE_MODE_SCREEN, UiTest_Mode());
    UiTest_Press("2nd CLEAR 2nd + CLEAR");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());

    UiTest_Press("2nd CLEAR 7 STO MATH ENTER");
    UiTest_Press("MODE DOWN DOWN RIGHT ENTER 2nd CLEAR");
    UiTest_Press("2nd + 2");
    TEST_ASSERT_EQUAL_INT(MODE_NORMAL, UiTest_Mode());
    assert_row_shown("Mem cleared");
    TEST_ASSERT_EQUAL_DOUBLE(0.0, *var('A'));
    TEST_ASSERT_FALSE_MESSAGE(CalcState_Get()->degrees, "MODE to its defaults");
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_second_and_alpha);
    RUN_TEST(test_busy_indicator);
    RUN_TEST(test_eos);
    RUN_TEST(test_two_minus_signs);
    RUN_TEST(test_entering_and_continuing);
    RUN_TEST(test_mode_screen);
    RUN_TEST(test_notation_and_decimals);
    RUN_TEST(test_scientific_entry);
    RUN_TEST(test_menus);
    RUN_TEST(test_leaving_edit_screens);
    RUN_TEST(test_storing);
    RUN_TEST(test_last_answer);
    RUN_TEST(test_last_entry);
    RUN_TEST(test_recall_ends_after_enter);
    RUN_TEST(test_clear);
    RUN_TEST(test_errors);
    RUN_TEST(test_reset);
    return UNITY_END();
}
