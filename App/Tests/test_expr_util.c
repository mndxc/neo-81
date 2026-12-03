/**
 * @file    test_expr_util.c
 * @brief   Host-side unit tests for expr_util.c pure expression-buffer functions.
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

/* -------------------------------------------------------------------------- */
/* Group 3: ExprUtil_MatrixTokenSizeBefore                                     */
/* -------------------------------------------------------------------------- */

static void test_matrix_size_before(void)
{
    /* "[A]" at pos=3 */
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, ExprUtil_MatrixTokenSizeBefore("[A]", 3), "[A] before pos=3");

    /* "[B]" at pos=3 */
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, ExprUtil_MatrixTokenSizeBefore("[B]", 3), "[B] before pos=3");

    /* "[C]" at pos=3 */
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, ExprUtil_MatrixTokenSizeBefore("[C]", 3), "[C] before pos=3");

    /* "[D]" — not a valid matrix token */
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, ExprUtil_MatrixTokenSizeBefore("[D]", 3), "[D] not a matrix token");

    /* pos < 3 — not enough bytes */
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, ExprUtil_MatrixTokenSizeBefore("[A]", 2), "pos=2 too small");

    /* mid-string: "det([A]" — matrix token ends at pos=7 */
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, ExprUtil_MatrixTokenSizeBefore("det([A]", 7), "[A] in mid-string");

    /* Not a bracket token */
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, ExprUtil_MatrixTokenSizeBefore("ABC", 3), "ABC not matrix");
}

/* -------------------------------------------------------------------------- */
/* Group 4: ExprUtil_MatrixTokenSizeAt                                         */
/* -------------------------------------------------------------------------- */

static void test_matrix_size_at(void)
{
    /* "[A]" starting at pos=0, len=3 */
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, ExprUtil_MatrixTokenSizeAt("[A]", 0, 3), "[A] at pos=0");

    /* "[B]" at pos=2 in "2+[B]", len=5 */
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, ExprUtil_MatrixTokenSizeAt("2+[B]", 2, 5), "[B] at pos=2");

    /* "[C]" */
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, ExprUtil_MatrixTokenSizeAt("[C]", 0, 3), "[C] at pos=0");

    /* "[D]" not valid */
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, ExprUtil_MatrixTokenSizeAt("[D]", 0, 3), "[D] not valid");

    /* pos+3 > len — not enough room */
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, ExprUtil_MatrixTokenSizeAt("[A]", 1, 3), "pos+3>len guard");

    /* Not a bracket */
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, ExprUtil_MatrixTokenSizeAt("ABC", 0, 3), "ABC not matrix");
}

/* -------------------------------------------------------------------------- */
/* Group 5: ExprUtil_MoveCursorLeft                                            */
/* -------------------------------------------------------------------------- */

static void test_cursor_left(void)
{
    uint8_t cur;

    /* ASCII — moves back one byte */
    cur = 3;
    ExprUtil_MoveCursorLeft("ABC", &cur);
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, cur, "ASCII left from 3");

    /* Already at 0 — no-op */
    cur = 0;
    ExprUtil_MoveCursorLeft("ABC", &cur);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, cur, "left from 0 is no-op");

    /* Multi-byte: "A√B" — cursor at 4 (after √=3 bytes) should jump to 1 */
    cur = 4;
    ExprUtil_MoveCursorLeft("A\xE2\x88\x9A"
                            "B",
                            &cur);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, cur, "left across 3-byte sqrt");

    /* Matrix token: "2+[A]" — cursor at 5 should jump to 2 */
    cur = 5;
    ExprUtil_MoveCursorLeft("2+[A]", &cur);
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, cur, "left across [A] matrix token");

    /* Matrix token: cursor at 3 in "[A]" — jumps to 0 */
    cur = 3;
    ExprUtil_MoveCursorLeft("[A]", &cur);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, cur, "left across [A] from pos=3");
}

/* -------------------------------------------------------------------------- */
/* Group 6: ExprUtil_MoveCursorRight                                           */
/* -------------------------------------------------------------------------- */

static void test_cursor_right(void)
{
    uint8_t cur;

    /* ASCII — moves forward one byte */
    cur = 0;
    ExprUtil_MoveCursorRight("ABC", 3, &cur);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, cur, "ASCII right from 0");

    /* Already at end — no-op */
    cur = 3;
    ExprUtil_MoveCursorRight("ABC", 3, &cur);
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, cur, "right at end is no-op");

    /* Multi-byte: "A√B" — cursor at 1 (start of √) should jump to 4 */
    cur = 1;
    ExprUtil_MoveCursorRight("A\xE2\x88\x9A"
                             "B",
                             5, &cur);
    TEST_ASSERT_EQUAL_INT_MESSAGE(4, cur, "right across 3-byte sqrt");

    /* Matrix token: "[A]+2" — cursor at 0 should jump to 3 */
    cur = 0;
    ExprUtil_MoveCursorRight("[A]+2", 5, &cur);
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, cur, "right across [A] matrix token");
}

/* -------------------------------------------------------------------------- */
/* Group 7: ExprUtil_InsertChar — insert mode                                  */
/* -------------------------------------------------------------------------- */

static void test_insert_char_insert_mode(void)
{
    char    buf[16];
    uint8_t len, cur;

    /* Insert 'X' at cursor=0 into "AB" → "XAB" */
    strcpy(buf, "AB");
    len = 2;
    cur = 0;
    ExprUtil_InsertChar(buf, &len, &cur, 16, true, 'X');
    TEST_ASSERT_EQUAL_STRING_MESSAGE("XAB", buf, "insert at start");
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, len, "len after insert at start");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, cur, "cursor after insert at start");

    /* Insert 'X' at cursor=2 (end) into "AB" → "ABX" */
    strcpy(buf, "AB");
    len = 2;
    cur = 2;
    ExprUtil_InsertChar(buf, &len, &cur, 16, true, 'X');
    TEST_ASSERT_EQUAL_STRING_MESSAGE("ABX", buf, "insert at end");
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, len, "len after insert at end");
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, cur, "cursor after insert at end");

    /* Buffer overflow — max_len=3, len=2 inserting one more: 2+1=3 > max_len=3?
     * Check: if (*len + 1 > max_len) return; → 2+1=3, 3>3 is false, so it inserts.
     * Actually max_len=2 test: len=1, max_len=2: 1+1=2 > 2? No, so inserts.
     * len=2, max_len=2: 2+1=3 > 2? Yes, so returns without inserting. */
    strcpy(buf, "AB");
    len = 2;
    cur = 1;
    ExprUtil_InsertChar(buf, &len, &cur, 2, true, 'X'); /* max_len=2, already 2 */
    TEST_ASSERT_EQUAL_STRING_MESSAGE("AB", buf, "insert blocked at max_len");
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, len, "len unchanged at max_len");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, cur, "cursor unchanged at max_len");
}

/* -------------------------------------------------------------------------- */
/* Group 8: ExprUtil_InsertChar — overwrite mode                               */
/* -------------------------------------------------------------------------- */

static void test_insert_char_overwrite_mode(void)
{
    char    buf[16];
    uint8_t len, cur;

    /* Overwrite 'A' with 'X' at cursor=0 in "ABC" → "XBC" */
    strcpy(buf, "ABC");
    len = 3;
    cur = 0;
    ExprUtil_InsertChar(buf, &len, &cur, 16, false, 'X');
    TEST_ASSERT_EQUAL_STRING_MESSAGE("XBC", buf, "overwrite ASCII");
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, len, "len unchanged after overwrite");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, cur, "cursor advances after overwrite");

    /* Overwrite 3-byte √ with 'X': "A√B" → "AXB"
     * buf = "A\xE2\x88\x9A" "B", len=5, cursor=1 (at start of √) */
    memcpy(buf, "A\xE2\x88\x9A"
                "B",
           6); /* includes null terminator */
    len = 5;
    cur = 1;
    ExprUtil_InsertChar(buf, &len, &cur, 16, false, 'X');
    TEST_ASSERT_EQUAL_STRING_MESSAGE("AXB", buf, "overwrite 3-byte sqrt");
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, len, "len decreases when overwriting multi-byte");
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, cur, "cursor advances past replacement");

    /* Overwrite matrix token [A] with 'X': "[A]+2" → "X+2"
     * cursor=0, len=5 */
    strcpy(buf, "[A]+2");
    len = 5;
    cur = 0;
    ExprUtil_InsertChar(buf, &len, &cur, 16, false, 'X');
    TEST_ASSERT_EQUAL_STRING_MESSAGE("X+2", buf, "overwrite [A] matrix token");
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, len, "len after overwrite [A]");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, cur, "cursor after overwrite [A]");

    /* Overwrite at end (cursor==len) behaves like insert */
    strcpy(buf, "AB");
    len = 2;
    cur = 2;
    ExprUtil_InsertChar(buf, &len, &cur, 16, false, 'X');
    TEST_ASSERT_EQUAL_STRING_MESSAGE("ABX", buf, "overwrite at end acts as insert");
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, len, "len after overwrite-at-end insert");
}

/* -------------------------------------------------------------------------- */
/* Group 9: ExprUtil_InsertStr                                                 */
/* -------------------------------------------------------------------------- */

static void test_insert_str(void)
{
    char    buf[16];
    uint8_t len, cur;

    /* Insert "sin(" at cursor=0 in empty buffer */
    buf[0] = '\0';
    len    = 0;
    cur    = 0;
    ExprUtil_InsertStr(buf, &len, &cur, 16, "sin(");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("sin(", buf, "insert str into empty");
    TEST_ASSERT_EQUAL_INT_MESSAGE(4, len, "len after insert str");
    TEST_ASSERT_EQUAL_INT_MESSAGE(4, cur, "cursor after insert str");

    /* Insert "√(" in middle: "sin(x" → "sin(√(x" */
    strcpy(buf, "sin(x");
    len = 5;
    cur = 4;
    ExprUtil_InsertStr(buf, &len, &cur, 16, "\xE2\x88\x9A(");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("sin(\xE2\x88\x9A(x", buf, "insert multi-byte str in middle");
    TEST_ASSERT_EQUAL_INT_MESSAGE(9, len, "len after multi-byte insert");
    TEST_ASSERT_EQUAL_INT_MESSAGE(8, cur, "cursor after multi-byte insert");

    /* Overflow guard: max_len=6, buf has 5 chars, inserting 2 → 7 >= 6, blocked */
    strcpy(buf, "ABCDE");
    len = 5;
    cur = 2;
    ExprUtil_InsertStr(buf, &len, &cur, 6, "XY");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("ABCDE", buf, "insert str blocked at overflow");
    TEST_ASSERT_EQUAL_INT_MESSAGE(5, len, "len unchanged at overflow");
}

/* -------------------------------------------------------------------------- */
/* Group 10: ExprUtil_DeleteAtCursor                                           */
/* -------------------------------------------------------------------------- */

static void test_delete_at_cursor(void)
{
    char    buf[16];
    uint8_t len, cur;

    /* Delete at cursor=0 — no-op */
    strcpy(buf, "ABC");
    len = 3;
    cur = 0;
    ExprUtil_DeleteAtCursor(buf, &len, &cur);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("ABC", buf, "delete at 0 is no-op");
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, len, "len unchanged at 0");

    /* Delete ASCII: "ABC", cursor=2 → "AC" */
    strcpy(buf, "ABC");
    len = 3;
    cur = 2;
    ExprUtil_DeleteAtCursor(buf, &len, &cur);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("AC", buf, "delete ASCII");
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, len, "len after ASCII delete");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, cur, "cursor after ASCII delete");

    /* Delete 3-byte √: "A√B", cursor=4 (after √) → "AB" */
    memcpy(buf, "A\xE2\x88\x9A"
                "B",
           6);
    len = 5;
    cur = 4;
    ExprUtil_DeleteAtCursor(buf, &len, &cur);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("AB", buf, "delete 3-byte sqrt");
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, len, "len after sqrt delete");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, cur, "cursor after sqrt delete");

    /* Delete matrix token [A]: "2+[A]", cursor=5 → "2+" */
    strcpy(buf, "2+[A]");
    len = 5;
    cur = 5;
    ExprUtil_DeleteAtCursor(buf, &len, &cur);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("2+", buf, "delete [A] matrix token");
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, len, "len after [A] delete");
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, cur, "cursor after [A] delete");

    /* Delete [B] in the middle: "det([B],1,2)", cursor=7 (after [B]) → "det(,1,2)" */
    strcpy(buf, "det([B],1");
    len = 9;
    cur = 7;
    ExprUtil_DeleteAtCursor(buf, &len, &cur);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("det(,1", buf, "delete [B] in middle");
    TEST_ASSERT_EQUAL_INT_MESSAGE(6, len, "len after [B] in middle delete");
    TEST_ASSERT_EQUAL_INT_MESSAGE(4, cur, "cursor after [B] in middle delete");
}

/* -------------------------------------------------------------------------- */
/* Group 11: ExprUtil_PrependAns                                               */
/* -------------------------------------------------------------------------- */

static void test_prepend_ans(void)
{
    char    buf[16];
    uint8_t len, cur;

    /* Empty buffer — ANS is prepended */
    buf[0] = '\0';
    len    = 0;
    cur    = 0;
    ExprUtil_PrependAns(buf, &len, &cur, 16);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("ANS", buf, "prepend ANS to empty");
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, len, "len = 3 after prepend");
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, cur, "cursor = 3 after prepend");

    /* Non-empty buffer — no-op */
    strcpy(buf, "1+2");
    len = 3;
    cur = 0;
    ExprUtil_PrependAns(buf, &len, &cur, 16);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("1+2", buf, "prepend ANS to non-empty is no-op");
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, len, "len unchanged for non-empty");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, cur, "cursor unchanged for non-empty");

    /* max_len too small (≤ 3) — no-op */
    buf[0] = '\0';
    len    = 0;
    cur    = 0;
    ExprUtil_PrependAns(buf, &len, &cur, 3);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, len, "prepend blocked when max_len=3");
}

/* -------------------------------------------------------------------------- */
/* Group 12: Round-trip cursor navigation                                      */
/* -------------------------------------------------------------------------- */

static void test_cursor_roundtrip(void)
{
    /* "A√[A]B" — byte layout: A(1) √(3) [A](3) B(1) = 8 bytes
     * Glyphs: A(0) √(1) [A](2) B(3)
     * Step right from 0 → 1 → 4 → 7 → 8 (end)
     * Step left  from 8 → 7 → 4 → 1 → 0 */
    const char *s   = "A\xE2\x88\x9A[A]B";
    uint8_t     len = 8;

    uint8_t cur = 0;
    ExprUtil_MoveCursorRight(s, len, &cur);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, cur, "right: 0→1 (A)");
    ExprUtil_MoveCursorRight(s, len, &cur);
    TEST_ASSERT_EQUAL_INT_MESSAGE(4, cur, "right: 1→4 (√)");
    ExprUtil_MoveCursorRight(s, len, &cur);
    TEST_ASSERT_EQUAL_INT_MESSAGE(7, cur, "right: 4→7 ([A])");
    ExprUtil_MoveCursorRight(s, len, &cur);
    TEST_ASSERT_EQUAL_INT_MESSAGE(8, cur, "right: 7→8 (B)");
    ExprUtil_MoveCursorRight(s, len, &cur);
    TEST_ASSERT_EQUAL_INT_MESSAGE(8, cur, "right: 8 at end, no-op");

    ExprUtil_MoveCursorLeft(s, &cur);
    TEST_ASSERT_EQUAL_INT_MESSAGE(7, cur, "left: 8→7 (B)");
    ExprUtil_MoveCursorLeft(s, &cur);
    TEST_ASSERT_EQUAL_INT_MESSAGE(4, cur, "left: 7→4 ([A])");
    ExprUtil_MoveCursorLeft(s, &cur);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, cur, "left: 4→1 (√)");
    ExprUtil_MoveCursorLeft(s, &cur);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, cur, "left: 1→0 (A)");
    ExprUtil_MoveCursorLeft(s, &cur);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, cur, "left: 0 at start, no-op");
}

/* -------------------------------------------------------------------------- */
/* main                                                                         */
/* -------------------------------------------------------------------------- */

void setUp(void)
{
}

void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_utf8_char_size);
    RUN_TEST(test_utf8_byte_to_glyph);
    RUN_TEST(test_matrix_size_before);
    RUN_TEST(test_matrix_size_at);
    RUN_TEST(test_cursor_left);
    RUN_TEST(test_cursor_right);
    RUN_TEST(test_insert_char_insert_mode);
    RUN_TEST(test_insert_char_overwrite_mode);
    RUN_TEST(test_insert_str);
    RUN_TEST(test_delete_at_cursor);
    RUN_TEST(test_prepend_ans);
    RUN_TEST(test_cursor_roundtrip);
    return UNITY_END();
}
