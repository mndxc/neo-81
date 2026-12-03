/**
 * @file    test_expr_buffer.c
 * @brief   Host-side unit tests for the ExprBuffer_t wrapper (expr_buffer.c).
 *
 * Build:
 *   cmake -S App/Tests -B build/tests && cmake --build build/tests
 *   ./build/tests/test_expr_buffer   # exits 0 on full pass
 */

#include "unity.h"
#include "../Inc/expr_util.h"
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

/* -------------------------------------------------------------------------- */
/* Minimal test framework (same macros as test_expr_util.c)                   */
/* -------------------------------------------------------------------------- */

/* -------------------------------------------------------------------------- */
/* Group 1: ExprBuffer_Clear                                                   */
/* -------------------------------------------------------------------------- */

static void test_clear(void)
{

    ExprBuffer_t b;
    /* Dirty state */
    strcpy(b.buf, "hello");
    b.len    = 5;
    b.cursor = 3;

    ExprBuffer_Clear(&b);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, b.len,    "clear: len == 0");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, b.cursor,    "clear: cursor == 0");
    TEST_ASSERT_EQUAL_INT_MESSAGE('\0', b.buf[0], "clear: buf[0] == nul");

    /* Clear on already-empty is a no-op */
    ExprBuffer_Clear(&b);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, b.len, "clear: double-clear is no-op");
}

/* -------------------------------------------------------------------------- */
/* Group 2: ExprBuffer_Insert — single character (insert mode)                */
/* -------------------------------------------------------------------------- */

static void test_insert_single_insert_mode(void)
{

    ExprBuffer_t b;
    ExprBuffer_Clear(&b);

    /* Append 'A' to empty buffer */
    char s1[] = "A";
    ExprBuffer_Insert(&b, true, s1);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("A", b.buf, "insert: 'A' into empty");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, b.len,   "insert: len == 1");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, b.cursor,   "insert: cursor == 1");

    /* Append '1' */
    char s2[] = "1";
    ExprBuffer_Insert(&b, true, s2);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("A1", b.buf, "insert: 'A1'");
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, b.len,    "insert: len == 2");

    /* Insert 'X' at cursor=0 (prepend) */
    b.cursor = 0;
    char s3[] = "X";
    ExprBuffer_Insert(&b, true, s3);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("XA1", b.buf, "insert: prepend 'X'");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, b.cursor,     "insert: cursor after prepend == 1");
}

/* -------------------------------------------------------------------------- */
/* Group 3: ExprBuffer_Insert — single character (overwrite mode)             */
/* -------------------------------------------------------------------------- */

static void test_insert_single_overwrite_mode(void)
{

    ExprBuffer_t b;
    ExprBuffer_Clear(&b);
    strcpy(b.buf, "ABC");
    b.len    = 3;
    b.cursor = 0;

    /* Overwrite 'A' with 'X' → "XBC" */
    char s[] = "X";
    ExprBuffer_Insert(&b, false, s);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("XBC", b.buf, "overwrite: 'A'→'X'");
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, b.len,     "overwrite: len unchanged");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, b.cursor,     "overwrite: cursor advances");
}

/* -------------------------------------------------------------------------- */
/* Group 4: ExprBuffer_Insert — multi-character string                        */
/* -------------------------------------------------------------------------- */

static void test_insert_multi(void)
{

    ExprBuffer_t b;
    ExprBuffer_Clear(&b);

    ExprBuffer_Insert(&b, true, "sin(");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("sin(", b.buf, "multi: 'sin(' into empty");
    TEST_ASSERT_EQUAL_INT_MESSAGE(4, b.len,      "multi: len == 4");
    TEST_ASSERT_EQUAL_INT_MESSAGE(4, b.cursor,      "multi: cursor == 4");

    /* Multi-char always inserts regardless of insert_mode=false */
    b.cursor = 0;
    ExprBuffer_Insert(&b, false, "cos(");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("cos(sin(", b.buf, "multi: 'cos(' prepended in overwrite mode");
    TEST_ASSERT_EQUAL_INT_MESSAGE(8, b.len,           "multi: len == 8");
}

/* -------------------------------------------------------------------------- */
/* Group 5: ExprBuffer_Delete (backspace)                                     */
/* -------------------------------------------------------------------------- */

static void test_delete(void)
{

    ExprBuffer_t b;
    ExprBuffer_Clear(&b);
    strcpy(b.buf, "ABC");
    b.len    = 3;
    b.cursor = 3;

    /* Delete 'C' */
    ExprBuffer_Delete(&b);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("AB", b.buf, "delete: 'C' removed");
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, b.len,    "delete: len == 2");
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, b.cursor,    "delete: cursor == 2");

    /* Delete 'B' */
    ExprBuffer_Delete(&b);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("A", b.buf,  "delete: 'B' removed");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, b.len,    "delete: len == 1");

    /* Delete at cursor=0 is a no-op */
    b.cursor = 0;
    ExprBuffer_Delete(&b);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("A", b.buf,  "delete: no-op at cursor=0");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, b.len,    "delete: len unchanged at cursor=0");
}

/* -------------------------------------------------------------------------- */
/* Group 6: ExprBuffer_Left / ExprBuffer_Right                                */
/* -------------------------------------------------------------------------- */

static void test_left_right(void)
{

    ExprBuffer_t b;
    ExprBuffer_Clear(&b);
    strcpy(b.buf, "ABC");
    b.len    = 3;
    b.cursor = 3;

    /* Move left three times */
    ExprBuffer_Left(&b);
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, b.cursor, "left: 3→2");
    ExprBuffer_Left(&b);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, b.cursor, "left: 2→1");
    ExprBuffer_Left(&b);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, b.cursor, "left: 1→0");
    ExprBuffer_Left(&b);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, b.cursor, "left: 0 is no-op");

    /* Move right three times */
    ExprBuffer_Right(&b);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, b.cursor, "right: 0→1");
    ExprBuffer_Right(&b);
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, b.cursor, "right: 1→2");
    ExprBuffer_Right(&b);
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, b.cursor, "right: 2→3");
    ExprBuffer_Right(&b);
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, b.cursor, "right: 3 is no-op");
}

/* -------------------------------------------------------------------------- */
/* Group 7: Invariant — cursor never exceeds len after sequence               */
/* -------------------------------------------------------------------------- */

static void test_invariants(void)
{

    ExprBuffer_t b;
    ExprBuffer_Clear(&b);

    /* Build "sin(" one char at a time */
    const char *chars[] = { "s", "i", "n", "(" };
    for (int i = 0; i < 4; i++) {
        ExprBuffer_Insert(&b, true, chars[i]);
        TEST_ASSERT_TRUE_MESSAGE(b.cursor <= b.len, "invariant: cursor <= len after insert");
    }

    /* Delete everything */
    while (b.len > 0) {
        ExprBuffer_Delete(&b);
        TEST_ASSERT_TRUE_MESSAGE(b.cursor <= b.len, "invariant: cursor <= len after delete");
    }
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, b.len,    "invariant: empty after all deletes");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, b.cursor,    "invariant: cursor=0 when empty");
    TEST_ASSERT_EQUAL_INT_MESSAGE('\0', b.buf[0], "invariant: buf null-terminated when empty");
}

/* -------------------------------------------------------------------------- */
/* Group 8: Overflow guard                                                     */
/* -------------------------------------------------------------------------- */

static void test_overflow_guard(void)
{

    ExprBuffer_t b;
    ExprBuffer_Clear(&b);

    /* Fill buffer to MAX_EXPR_LEN - 1 bytes */
    char fill[2] = "A";
    while (b.len < MAX_EXPR_LEN - 1) {
        ExprBuffer_Insert(&b, true, fill);
    }
    TEST_ASSERT_EQUAL_INT_MESSAGE(MAX_EXPR_LEN - 1, b.len, "overflow: filled to MAX-1");

    /* One more insert must be blocked */
    uint8_t len_before = b.len;
    ExprBuffer_Insert(&b, true, fill);
    TEST_ASSERT_EQUAL_INT_MESSAGE(len_before, b.len, "overflow: insert blocked at capacity");
    TEST_ASSERT_TRUE_MESSAGE(b.cursor <= b.len, "overflow: cursor still valid");
}

/* -------------------------------------------------------------------------- */
/* main                                                                        */
/* -------------------------------------------------------------------------- */

void setUp(void)
{
}

void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_clear);
    RUN_TEST(test_insert_single_insert_mode);
    RUN_TEST(test_insert_single_overwrite_mode);
    RUN_TEST(test_insert_multi);
    RUN_TEST(test_delete);
    RUN_TEST(test_left_right);
    RUN_TEST(test_invariants);
    RUN_TEST(test_overflow_guard);
    return UNITY_END();
}
