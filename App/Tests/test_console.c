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

static const console_hooks_t hooks = {.write = out, .info = info, .bq = bq, .keys = keys, .lcd = lcd, .dfu = dfu};

void setUp(void)
{
    s_out[0] = s_keys[0] = '\0';
    s_info = s_bq = s_dfu = 0;
    s_lcd                 = -1;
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
    RUN_TEST(test_bad_key_check);
    RUN_TEST(test_long_line_is_cut_not_overrun);
    return UNITY_END();
}
