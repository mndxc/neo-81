/**
 * @file    test_line_edit.c
 * @brief   The shared line editor (line_edit.c) on the host: a view over
 *          the caller's buffer, and its key handler.
 */
#include "unity.h"
#include "line_edit.h"
#include <string.h>

static char       buf[96];
static LineEdit_t le;
static bool       ins;

static const LineEditOptions_t k_any    = {LE_TEXT_ANY, "X", 0};
static const LineEditOptions_t k_number = {LE_TEXT_NUMBER, NULL, 0};
static const LineEditOptions_t k_param  = {LE_TEXT_ANY, "T", 0};
static const LineEditOptions_t k_name   = {LE_TEXT_NAME, NULL, 3};

void setUp(void)
{
    buf[0] = '\0';
    LineEdit_Attach(&le, buf, sizeof(buf));
    ins = false;
}

void tearDown(void) {}

static void set(const char *s, uint8_t cursor)
{
    strcpy(buf, s);
    LineEdit_Attach(&le, buf, sizeof(buf));
    le.cursor = cursor;
}

static void check(const char *text, uint8_t cursor)
{
    TEST_ASSERT_EQUAL_STRING(text, buf);
    TEST_ASSERT_EQUAL_UINT8(strlen(text), le.len);
    TEST_ASSERT_EQUAL_UINT8(cursor, le.cursor);
}

static void test_attach_puts_the_cursor_at_the_end(void)
{
    set("12+3", 4);
    check("12+3", 4);
}

static void test_typing_inserts_or_overwrites(void)
{
    LineEdit_Type(&le, "A", true);
    LineEdit_Type(&le, "1", true);
    check("A1", 2);
    le.cursor = 0;
    LineEdit_Type(&le, "X", true);
    check("XA1", 1);
    LineEdit_Type(&le, "B", false);   /* overwrite: A -> B */
    check("XB1", 2);
}

static void test_text_longer_than_a_character_is_inserted(void)
{
    set("2", 0);
    LineEdit_Type(&le, "sin ", false);
    check("sin 2", 4);
}

static void test_overwrite_replaces_a_matrix_name_whole(void)
{
    set("[A]+1", 0);
    LineEdit_Type(&le, "2", false);
    check("2+1", 1);
}

static void test_left_right_stop_at_the_ends(void)
{
    set("ABC", 3);
    TEST_ASSERT_TRUE(LineEdit_Left(&le));
    TEST_ASSERT_TRUE(LineEdit_Left(&le));
    TEST_ASSERT_TRUE(LineEdit_Left(&le));
    TEST_ASSERT_FALSE(LineEdit_Left(&le));
    TEST_ASSERT_EQUAL_UINT8(0, le.cursor);
    for (int i = 0; i < 3; i++)
        TEST_ASSERT_TRUE(LineEdit_Right(&le));
    TEST_ASSERT_FALSE(LineEdit_Right(&le));
    TEST_ASSERT_EQUAL_UINT8(3, le.cursor);
}

static void test_left_right_step_over_utf8_and_matrix_names(void)
{
    set("\xE2\x88\x9A[B]", 6);   /* √[B] */
    LineEdit_Left(&le);
    TEST_ASSERT_EQUAL_UINT8(3, le.cursor);
    LineEdit_Left(&le);
    TEST_ASSERT_EQUAL_UINT8(0, le.cursor);
    LineEdit_Right(&le);
    TEST_ASSERT_EQUAL_UINT8(3, le.cursor);
}

static void test_the_line_never_overflows(void)
{
    char small[4] = "";
    LineEdit_Attach(&le, small, sizeof(small));
    TEST_ASSERT_TRUE(LineEdit_Type(&le, "1", true));
    TEST_ASSERT_TRUE(LineEdit_Type(&le, "2", true));
    TEST_ASSERT_TRUE(LineEdit_Type(&le, "3", true));
    TEST_ASSERT_FALSE(LineEdit_Type(&le, "4", true));
    TEST_ASSERT_FALSE(LineEdit_Insert(&le, "ab"));
    TEST_ASSERT_EQUAL_STRING("123", small);
    le.cursor = 0;
    TEST_ASSERT_TRUE(LineEdit_Type(&le, "9", false));   /* overwriting never grows */
    TEST_ASSERT_EQUAL_STRING("923", small);
}

static void test_clear_empties_the_line(void)
{
    set("hello", 3);
    LineEdit_Clear(&le);
    check("", 0);
}

/* --- LineEdit_HandleKey ---------------------------------------------------- */

static LineEditResult_t key(Token_t t, const LineEditOptions_t *opt)
{
    return LineEdit_HandleKey(&le, t, opt, &ins);
}

static void test_keys_type_their_text(void)
{
    TEST_ASSERT_EQUAL(LE_EDITED, key(TOKEN_2, &k_any));
    TEST_ASSERT_EQUAL(LE_EDITED, key(TOKEN_SIN, &k_any));
    TEST_ASSERT_EQUAL(LE_EDITED, key(TOKEN_X_T, &k_any));
    check("2sin X", 6);
}

static void test_x_t_types_what_the_editor_says(void)
{
    key(TOKEN_X_T, &k_param);
    check("T", 1);
    TEST_ASSERT_EQUAL(LE_IGNORED, key(TOKEN_X_T, &k_number));
}

static void test_ins_toggles_the_mode(void)
{
    TEST_ASSERT_EQUAL(LE_MOVED, key(TOKEN_INS, &k_any));
    TEST_ASSERT_TRUE(ins);
    set("13", 1);
    key(TOKEN_2, &k_any);
    check("123", 2);
}

static void test_left_at_the_start_is_for_the_screen(void)
{
    set("1", 1);
    TEST_ASSERT_EQUAL(LE_MOVED, key(TOKEN_LEFT, &k_any));
    TEST_ASSERT_EQUAL(LE_IGNORED, key(TOKEN_LEFT, &k_any));
    TEST_ASSERT_EQUAL(LE_MOVED, key(TOKEN_RIGHT, &k_any));
    TEST_ASSERT_EQUAL(LE_NOCHANGE, key(TOKEN_RIGHT, &k_any));
}

static void test_clear_on_an_empty_line_is_for_the_screen(void)
{
    set("12", 2);
    TEST_ASSERT_EQUAL(LE_EDITED, key(TOKEN_CLEAR, &k_any));
    TEST_ASSERT_EQUAL(LE_IGNORED, key(TOKEN_CLEAR, &k_any));
}

static void test_del_at_the_start_changes_nothing(void)
{
    set("12", 0);
    TEST_ASSERT_EQUAL(LE_NOCHANGE, key(TOKEN_DEL, &k_any));
    check("12", 0);
}

static void test_matrices(void)
{
    TEST_ASSERT_EQUAL(LE_IGNORED, key(TOKEN_MATRX, &k_any));   /* the screen opens the menu */
    TEST_ASSERT_EQUAL(LE_EDITED, key(TOKEN_MTRX_A, &k_any));
    check("[A]", 3);
    TEST_ASSERT_EQUAL(LE_IGNORED, key(TOKEN_MTRX_B, &k_number));
    check("[A]", 3);
}

static void test_toggle_sign_keeps_the_cursor_on_its_character(void)
{
    set("12", 1);
    TEST_ASSERT_TRUE(LineEdit_ToggleSign(&le));
    check("-12", 2);
    TEST_ASSERT_TRUE(LineEdit_ToggleSign(&le));
    check("12", 1);
    char small[3] = "12";
    LineEdit_Attach(&le, small, sizeof(small));
    TEST_ASSERT_FALSE(LineEdit_ToggleSign(&le));
    TEST_ASSERT_EQUAL_STRING("12", small);
}

static void test_a_number_takes_digits_and_one_point(void)
{
    key(TOKEN_1, &k_number);
    key(TOKEN_DECIMAL, &k_number);
    key(TOKEN_5, &k_number);
    TEST_ASSERT_EQUAL(LE_NOCHANGE, key(TOKEN_DECIMAL, &k_number));
    TEST_ASSERT_EQUAL(LE_IGNORED, key(TOKEN_SIN, &k_number));
    TEST_ASSERT_EQUAL(LE_IGNORED, key(TOKEN_A, &k_number));
    check("1.5", 3);
}

/* A name: letters, digits, '.' and θ, at most max_chars characters
 * (θ is two bytes but one character); typing over one doesn't add any. */
static void test_a_name_takes_letters_digits_point_theta(void)
{
    key(TOKEN_A, &k_name);
    key(TOKEN_THETA, &k_name);
    TEST_ASSERT_EQUAL(LE_IGNORED, key(TOKEN_SIN, &k_name));
    TEST_ASSERT_EQUAL(LE_IGNORED, key(TOKEN_X_T, &k_name));
    key(TOKEN_DECIMAL, &k_name);
    check("A\xCE\xB8.", 4);
    TEST_ASSERT_EQUAL(LE_NOCHANGE, key(TOKEN_1, &k_name));
    le.cursor = 0;
    TEST_ASSERT_EQUAL(LE_EDITED, key(TOKEN_1, &k_name));
    check("1\xCE\xB8.", 1);
    ins = true;
    TEST_ASSERT_EQUAL(LE_NOCHANGE, key(TOKEN_2, &k_name));
}

static void test_keys_that_type_nothing_are_ignored(void)
{
    TEST_ASSERT_EQUAL(LE_IGNORED, key(TOKEN_ENTER, &k_any));
    TEST_ASSERT_EQUAL(LE_IGNORED, key(TOKEN_UP, &k_any));
    TEST_ASSERT_EQUAL(LE_IGNORED, key(TOKEN_MATH, &k_any));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_attach_puts_the_cursor_at_the_end);
    RUN_TEST(test_typing_inserts_or_overwrites);
    RUN_TEST(test_text_longer_than_a_character_is_inserted);
    RUN_TEST(test_overwrite_replaces_a_matrix_name_whole);
    RUN_TEST(test_left_right_stop_at_the_ends);
    RUN_TEST(test_left_right_step_over_utf8_and_matrix_names);
    RUN_TEST(test_the_line_never_overflows);
    RUN_TEST(test_clear_empties_the_line);
    RUN_TEST(test_keys_type_their_text);
    RUN_TEST(test_x_t_types_what_the_editor_says);
    RUN_TEST(test_ins_toggles_the_mode);
    RUN_TEST(test_left_at_the_start_is_for_the_screen);
    RUN_TEST(test_clear_on_an_empty_line_is_for_the_screen);
    RUN_TEST(test_del_at_the_start_changes_nothing);
    RUN_TEST(test_matrices);
    RUN_TEST(test_toggle_sign_keeps_the_cursor_on_its_character);
    RUN_TEST(test_a_number_takes_digits_and_one_point);
    RUN_TEST(test_a_name_takes_letters_digits_point_theta);
    RUN_TEST(test_keys_that_type_nothing_are_ignored);
    return UNITY_END();
}
