/**
 * @file    test_console.c
 * @brief   The USB console's pure part (console.c): line editing, command
 *          dispatch, and the key-name check that keeps a bad script from
 *          pressing anything.
 */

#include <string.h>
#include "unity.h"
#include "console.h"

/* key_names.c presses keys through these; the console never calls them. */
void Dispatch_HardwareKey(uint8_t key_id) { (void)key_id; }
void Calc_PressOn(void) {}

static char s_out[4096];
static int  s_info, s_bq, s_dfu;
static int  s_watch; /* the last watch hook's argument, -1 for none */
static int  s_lcd; /* the last lcd hook's argument, -1 for none */
static char s_keys[CONSOLE_LINE_MAX];

static void out(const char *s, size_t n)
{
    size_t len = strlen(s_out);
    if (len + n < sizeof s_out) {
        memcpy(s_out + len, s, n);
        s_out[len + n] = '\0';
    }
}
static void info(void) { s_info++; }
static void bq(void) { s_bq++; }
static void keys(const char *k) { strcpy(s_keys, k); }
static void dfu(void) { s_dfu++; }
static void lcd(console_lcd_t what) { s_lcd = (int)what; }
static void watch(bool on) { s_watch = on; }

static const console_hooks_t hooks = {
    .write = out, .info = info, .bq = bq, .keys = keys, .watch = watch, .lcd = lcd, .dfu = dfu};

void setUp(void)
{
    s_out[0] = s_keys[0] = '\0';
    s_info = s_bq = s_dfu = 0;
    s_lcd = s_watch = -1;
    Console_Init(&hooks);
}
void tearDown(void) {}

static void type(const char *s) { Console_Input(s, strlen(s)); }

static void test_echo_and_prompt(void)
{
    type("in");
    TEST_ASSERT_EQUAL_STRING("in", s_out);
    type("fo\r");
    TEST_ASSERT_EQUAL_STRING("info\r\n> ", s_out);
    TEST_ASSERT_EQUAL_INT(1, s_info);
}

static void test_crlf_runs_once_and_lf_alone_works(void)
{
    type("bq\r\n");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, s_bq, "CR LF is one line end");
    TEST_ASSERT_EQUAL_STRING("bq\r\n> ", s_out);
    type("bq\n");
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, s_bq, "LF alone ends a line too");
}

static void test_backspace_edits(void)
{
    type("inf\x7f\x7f"
         "fo\r");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s_info, "\"ifo\" is no command");
    setUp();
    type("bqx\bq\x7f\r");
    TEST_ASSERT_EQUAL_INT(1, s_bq);
    setUp();
    type("\b\b");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("", s_out, "nothing to erase: nothing echoed");
}

static void test_dfu_command(void)
{
    type("dfu\r");
    TEST_ASSERT_EQUAL_INT(1, s_dfu);
    TEST_ASSERT_NOT_NULL(strstr(s_out, "0483:df11"));
}

static void test_lcd_commands(void)
{
    static const struct {
        const char *line;
        int         what;
    } cases[] = {
        {"lcd\r", CONSOLE_LCD_STATUS},
        {"lcd pattern\r", CONSOLE_LCD_PATTERN},
        {"lcd  redraw\r", CONSOLE_LCD_REDRAW},
        {"lcd cpu\r", CONSOLE_LCD_CPU},
        {"lcd dma\r", CONSOLE_LCD_DMA},
    };
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        setUp();
        type(cases[i].line);
        TEST_ASSERT_EQUAL_INT_MESSAGE(cases[i].what, s_lcd, cases[i].line);
    }
    setUp();
    type("lcd sparkle\r");
    TEST_ASSERT_EQUAL_INT_MESSAGE(-1, s_lcd, "an unknown lcd command does nothing");
    TEST_ASSERT_NOT_NULL(strstr(s_out, "lcd: no \"sparkle\""));
}

static void test_unknown_command(void)
{
    type("dance\r");
    TEST_ASSERT_NOT_NULL(strstr(s_out, "dance: no such command"));
}

static void test_help_lists_commands(void)
{
    type("help\r");
    TEST_ASSERT_NOT_NULL(strstr(s_out, "info"));
    TEST_ASSERT_NOT_NULL(strstr(s_out, "keys NAME"));
}

static void test_keys_pass_through_when_all_names_are_keys(void)
{
    type("keys  2nd x^2 2 ENTER\r");
    TEST_ASSERT_EQUAL_STRING("2nd x^2 2 ENTER", s_keys);
    TEST_ASSERT_NOT_NULL(strstr(s_out, "ok\r\n"));
    setUp();
    type("keys ON CLEAR\r");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("ON CLEAR", s_keys, "ON isn't in the matrix but is a key");
}

static void test_keys_with_a_bad_name_press_nothing(void)
{
    type("keys 2 + SQRT 2 ENTER\r");
    TEST_ASSERT_EQUAL_STRING("", s_keys);
    TEST_ASSERT_NOT_NULL(strstr(s_out, "no key named \"SQRT\""));
    setUp();
    type("keys\r");
    TEST_ASSERT_EQUAL_STRING("", s_keys);
    TEST_ASSERT_NOT_NULL(strstr(s_out, "give key names"));
}

/* keys watch: each key the scan produces is printed, by the matrix
 * position, the key's name and its TI-81 key ID, until any input stops it. */
static void test_keys_watch_prints_scanned_keys_until_stopped(void)
{
    type("keys watch\r");
    TEST_ASSERT_EQUAL_INT(1, s_watch);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("", s_keys, "watch isn't a key name to press");
    TEST_ASSERT_NULL_MESSAGE(strstr(s_out, "> "), "no prompt while watching");

    s_out[0]                  = '\0';
    const kp_watch_t up       = {.ms = 1234, .row = 1, .col = 3, .what = KP_WATCH_PRESS};
    const kp_watch_t up_again = {.ms = 1634, .row = 1, .col = 3, .what = KP_WATCH_REPEAT};
    const kp_watch_t on       = {.ms = 2000, .row = KP_ON_ROW, .col = KP_ON_COL, .what = KP_WATCH_PRESS};
    const kp_watch_t ghost    = {.ms = 2100, .row = 4, .col = 1, .what = KP_WATCH_GHOST};
    const kp_watch_t held_on  = {.ms = 5, .row = KP_ON_ROW, .col = KP_ON_COL, .what = KP_WATCH_ON_HELD};
    Console_KeyEvent(&up);
    TEST_ASSERT_EQUAL_STRING("    1234 ms  R2C4   UP     key 26\r\n", s_out);
    s_out[0] = '\0';
    Console_KeyEvent(&up_again);
    TEST_ASSERT_EQUAL_STRING("    1634 ms  R2C4   UP     key 26  repeat\r\n", s_out);
    s_out[0] = '\0';
    Console_KeyEvent(&on);
    TEST_ASSERT_EQUAL_STRING("    2000 ms  R10C1  ON     (PA0)\r\n", s_out);
    s_out[0] = '\0';
    Console_KeyEvent(&ghost);
    TEST_ASSERT_EQUAL_STRING("    2100 ms  R5C2   SIN    key 36  ignored: may be a ghost\r\n", s_out);
    s_out[0] = '\0';
    Console_KeyEvent(&held_on);
    TEST_ASSERT_EQUAL_STRING("       5 ms  R10C1  ON     (PA0)  ignored: held since start or off\r\n", s_out);

    s_out[0] = '\0';
    type("info\r");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s_watch, "any input stops the watch");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s_info, "and is not a command");
    TEST_ASSERT_NOT_NULL(strstr(s_out, "> "));
    s_out[0] = '\0';
    Console_KeyEvent(&up);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("", s_out, "nothing printed once stopped");
    type("info\r");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, s_info, "commands run again");

    setUp();
    type("keys watch\r");
    type("\n");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, s_watch, "the LF of the command's CR LF, read apart, doesn't stop it");
    type("\n");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s_watch, "a second one does");
}

static void test_bad_key_check(void)
{
    TEST_ASSERT_NULL(Console_BadKey("1 + 1 ENTER"));
    TEST_ASSERT_NULL(Console_BadKey(""));
    TEST_ASSERT_EQUAL_STRING("enter", Console_BadKey("1 enter"));
    TEST_ASSERT_NOT_NULL_MESSAGE(Console_BadKey("ENTERENTERENTERENTER"), "too long to be a name");
}

static void test_long_line_is_cut_not_overrun(void)
{
    char line[CONSOLE_LINE_MAX + 40];
    memset(line, 'a', sizeof line - 1);
    line[sizeof line - 1] = '\0';
    type(line);
    TEST_ASSERT_EQUAL_size_t(CONSOLE_LINE_MAX - 1u, strlen(s_out));
    type("\r");
    TEST_ASSERT_NOT_NULL(strstr(s_out, "no such command"));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_echo_and_prompt);
    RUN_TEST(test_crlf_runs_once_and_lf_alone_works);
    RUN_TEST(test_backspace_edits);
    RUN_TEST(test_dfu_command);
    RUN_TEST(test_lcd_commands);
    RUN_TEST(test_unknown_command);
    RUN_TEST(test_help_lists_commands);
    RUN_TEST(test_keys_pass_through_when_all_names_are_keys);
    RUN_TEST(test_keys_with_a_bad_name_press_nothing);
    RUN_TEST(test_keys_watch_prints_scanned_keys_until_stopped);
    RUN_TEST(test_bad_key_check);
    RUN_TEST(test_long_line_is_cut_not_overrun);
    return UNITY_END();
}
