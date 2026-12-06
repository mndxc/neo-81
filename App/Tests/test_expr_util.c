/**
 * @file    test_expr_util.c
 * @brief   Host-side unit tests for expr_util.c: UTF-8 helpers. The editing
 *          itself is the shared line editor (test_line_edit.c).
 *
 * Build:
 *   cmake -S App/Tests -B build/tests && cmake --build build/tests
 *   ./build/tests/test_expr_util   # exits 0 on full pass
 *
 * Soft-fail: every test group runs even if earlier groups fail.  Final
 * exit code is non-zero if any failure was recorded.
 */

#include "unity.h"
#include "../Inc/expr_util.h"
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

/* -------------------------------------------------------------------------- */
/* Group 1: ExprUtil_Utf8CharSize                                               */
/* -------------------------------------------------------------------------- */

static void test_utf8_char_size(void)
{
    /* Null terminator */
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, ExprUtil_Utf8CharSize(""), "null terminator");

    /* ASCII */
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, ExprUtil_Utf8CharSize("A"), "ASCII 'A'");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, ExprUtil_Utf8CharSize("1"), "ASCII '1'");

    /* 2-byte: π U+03C0 = 0xCF 0x80 */
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, ExprUtil_Utf8CharSize("\xCF\x80"), "2-byte pi");

    /* 3-byte: √ U+221A = 0xE2 0x88 0x9A */
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, ExprUtil_Utf8CharSize("\xE2\x88\x9A"), "3-byte sqrt");

    /* 3-byte: ↑ U+2191 = 0xE2 0x86 0x91 */
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, ExprUtil_Utf8CharSize("\xE2\x86\x91"), "3-byte up-arrow");

    /* Continuation byte (0x80) treated as 1 to avoid stalling */
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, ExprUtil_Utf8CharSize("\x80"), "continuation byte");

    /* 4-byte sequence start (0xF0) */
    TEST_ASSERT_EQUAL_INT_MESSAGE(4, ExprUtil_Utf8CharSize("\xF0\x9F\x98\x80"), "4-byte emoji");
}

/* -------------------------------------------------------------------------- */
/* Group 2: ExprUtil_Utf8ByteToGlyph                                            */
/* -------------------------------------------------------------------------- */

static void test_utf8_byte_to_glyph(void)
{
    /* ASCII-only string "ABC" */
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, ExprUtil_Utf8ByteToGlyph("ABC", 0), "glyph 0 of ASCII");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, ExprUtil_Utf8ByteToGlyph("ABC", 1), "glyph 1 of ASCII");
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, ExprUtil_Utf8ByteToGlyph("ABC", 3), "glyph 3 (end) of ASCII");

    /* "A√B": A=1B, √=3B, B=1B → byte 0=glyph 0, byte 1=glyph 1, byte 4=glyph 2 */
    const char *s = "A\xE2\x88\x9A"
                    "B";
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, ExprUtil_Utf8ByteToGlyph(s, 0), "byte 0 = glyph 0");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, ExprUtil_Utf8ByteToGlyph(s, 1), "byte 1 = glyph 1 (start of sqrt)");
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, ExprUtil_Utf8ByteToGlyph(s, 4), "byte 4 = glyph 2 (B)");
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, ExprUtil_Utf8ByteToGlyph(s, 5), "byte 5 = glyph 3 (end)");
}

void setUp(void) {}

void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_utf8_char_size);
    RUN_TEST(test_utf8_byte_to_glyph);
    return UNITY_END();
}
