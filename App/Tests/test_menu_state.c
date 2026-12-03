/**
 * @file    test_menu_state.c
 * @brief   Host-side unit tests for MenuState_t navigation helpers (menu_state.c).
 *
 * Build:
 *   cmake -S App/Tests -B build-tests && cmake --build build-tests
 *   ./build-tests/test_menu_state   # exits 0 on full pass
 */

#include "unity.h"
#include "../Inc/menu_state.h"
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

/* -------------------------------------------------------------------------- */
/* Group 1: MenuState_MoveUp boundaries                                        */
/* -------------------------------------------------------------------------- */

/* Invariants:
 *   - Cursor decrements within the visible window; scroll only decrements when cursor is 0.
 *   - At absolute top (cursor=0, scroll=0) no state changes — move is idempotent.
 *   - Single-item list: no movement regardless of initial state.
 *   - NOT tested: window_size > total_items (all items visible, scroll always 0).         */
static void test_move_up(void)
{

    MenuState_t s;

    /* At top (cursor=0, scroll=0): nothing changes */
    s.cursor = 0; s.scroll = 0; s.tab = 0; s.return_mode = MODE_NORMAL;
    MenuState_MoveUp(&s, 5, 3);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s.cursor, "MoveUp at top: cursor stays 0");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s.scroll, "MoveUp at top: scroll stays 0");

    /* cursor > 0: cursor decrements, scroll unchanged */
    s.cursor = 2; s.scroll = 0;
    MenuState_MoveUp(&s, 5, 3);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, s.cursor, "MoveUp cursor>0: cursor--");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s.scroll, "MoveUp cursor>0: scroll unchanged");

    /* cursor = 0, scroll > 0: scroll decrements */
    s.cursor = 0; s.scroll = 3;
    MenuState_MoveUp(&s, 10, 3);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s.cursor, "MoveUp scroll>0: cursor stays 0");
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, s.scroll, "MoveUp scroll>0: scroll--");

    /* cursor = 0, scroll = 1 → scroll hits 0 */
    s.cursor = 0; s.scroll = 1;
    MenuState_MoveUp(&s, 10, 3);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s.scroll, "MoveUp scroll=1: scroll becomes 0");

    /* Single-item list at top: no movement */
    s.cursor = 0; s.scroll = 0;
    MenuState_MoveUp(&s, 1, 3);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s.cursor, "MoveUp single-item: cursor stays 0");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s.scroll, "MoveUp single-item: scroll stays 0");
}

/* -------------------------------------------------------------------------- */
/* Group 2: MenuState_MoveDown boundaries                                      */
/* -------------------------------------------------------------------------- */

/* Invariants:
 *   - Cursor increments within the visible window; scroll only increments when cursor is
 *     at visible-1 AND the next item below actually exists.
 *   - At absolute last item (scroll+cursor == total-1) no state changes.
 *   - Symmetric to test_move_up: any asymmetry between Up and Down is a bug.
 *   - NOT tested: list where total == window_size (scroll stays 0 throughout).            */
static void test_move_down(void)
{

    MenuState_t s;

    /* At last item: nothing changes */
    s.cursor = 2; s.scroll = 2; s.tab = 0; s.return_mode = MODE_NORMAL;
    MenuState_MoveDown(&s, 5, 3); /* absolute = 4 = last of 5 */
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, s.cursor, "MoveDown at last: cursor stays");
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, s.scroll, "MoveDown at last: scroll stays");

    /* cursor < visible-1: cursor increments */
    s.cursor = 0; s.scroll = 0;
    MenuState_MoveDown(&s, 5, 3);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, s.cursor, "MoveDown cursor<visible-1: cursor++");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s.scroll, "MoveDown cursor<visible-1: scroll unchanged");

    /* cursor = visible-1 (window full): scroll increments */
    s.cursor = 2; s.scroll = 0;
    MenuState_MoveDown(&s, 5, 3); /* absolute=2, next=3 exists */
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, s.cursor, "MoveDown cursor=visible-1: cursor stays");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, s.scroll, "MoveDown cursor=visible-1: scroll++");

    /* Single-item list: no movement */
    s.cursor = 0; s.scroll = 0;
    MenuState_MoveDown(&s, 1, 3);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s.cursor, "MoveDown single-item: cursor stays 0");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s.scroll, "MoveDown single-item: scroll stays 0");

    /* Exactly 2 items, visible=3: cursor goes 0→1, then stops */
    s.cursor = 0; s.scroll = 0;
    MenuState_MoveDown(&s, 2, 3);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, s.cursor, "MoveDown 2-item: cursor becomes 1");
    MenuState_MoveDown(&s, 2, 3);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, s.cursor, "MoveDown 2-item at last: cursor stays 1");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s.scroll, "MoveDown 2-item at last: scroll stays 0");
}

/* -------------------------------------------------------------------------- */
/* Group 3: MenuState_PrevTab / MenuState_NextTab                              */
/* -------------------------------------------------------------------------- */

/* Invariants:
 *   - Any tab switch (prev or next) resets cursor and scroll to 0 regardless of prior state.
 *   - Tab clamps at 0 (PrevTab) and num_tabs-1 (NextTab) — does not wrap.
 *   - NOT tested: num_tabs=0, tabs with differing visible-window sizes.                   */
static void test_tab_move(void)
{

    MenuState_t s;
    s.tab = 2; s.cursor = 3; s.scroll = 1; s.return_mode = MODE_NORMAL;

    /* PrevTab: tab decrements, cursor/scroll reset */
    MenuState_PrevTab(&s, 5);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, s.tab, "PrevTab: tab--");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s.cursor, "PrevTab: cursor reset");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s.scroll, "PrevTab: scroll reset");

    /* PrevTab at tab 0: stops at 0 */
    s.tab = 0; s.cursor = 2; s.scroll = 1;
    MenuState_PrevTab(&s, 5);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s.tab, "PrevTab at 0: tab stays 0");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s.cursor, "PrevTab at 0: cursor reset");

    /* NextTab: tab increments, cursor/scroll reset */
    s.tab = 1; s.cursor = 3; s.scroll = 2;
    MenuState_NextTab(&s, 5);
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, s.tab, "NextTab: tab++");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s.cursor, "NextTab: cursor reset");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s.scroll, "NextTab: scroll reset");

    /* NextTab at last tab: stops */
    s.tab = 4; s.cursor = 1; s.scroll = 0;
    MenuState_NextTab(&s, 5);
    TEST_ASSERT_EQUAL_INT_MESSAGE(4, s.tab, "NextTab at last: tab stays");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, s.cursor, "NextTab at last: cursor reset");
}

/* -------------------------------------------------------------------------- */
/* Group 4: MenuState_DigitToIndex                                             */
/* -------------------------------------------------------------------------- */

/* Invariants:
 *   - TOKEN_1..TOKEN_9 map to indices 0..8; TOKEN_0 maps to index 9 (TI-81 10-key layout).
 *   - Returns -1 when the computed index >= total or token is not a digit.
 *   - Boundary: TOKEN_N with total=N returns N-1 (valid); total=N-1 returns -1.
 *   - NOT tested: total=0 edge case.                                                      */
static void test_digit_to_index(void)
{

    /* TOKEN_1..TOKEN_9 map to 0..8 */
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, MenuState_DigitToIndex(TOKEN_1, 10), "TOKEN_1 -> 0");
    TEST_ASSERT_EQUAL_INT_MESSAGE(4, MenuState_DigitToIndex(TOKEN_5, 10), "TOKEN_5 -> 4");
    TEST_ASSERT_EQUAL_INT_MESSAGE(8, MenuState_DigitToIndex(TOKEN_9, 10), "TOKEN_9 -> 8");

    /* TOKEN_0 maps to index 9 */
    TEST_ASSERT_EQUAL_INT_MESSAGE(9, MenuState_DigitToIndex(TOKEN_0, 10), "TOKEN_0 -> 9");

    /* Out-of-range: index >= total */
    TEST_ASSERT_EQUAL_INT_MESSAGE(-1, MenuState_DigitToIndex(TOKEN_5, 4), "TOKEN_5 out of range");
    TEST_ASSERT_EQUAL_INT_MESSAGE(-1, MenuState_DigitToIndex(TOKEN_0, 9), "TOKEN_0 out of 9-item list");

    /* Non-digit tokens return -1 */
    TEST_ASSERT_EQUAL_INT_MESSAGE(-1, MenuState_DigitToIndex(TOKEN_ENTER, 10), "TOKEN_ENTER -> -1");
    TEST_ASSERT_EQUAL_INT_MESSAGE(-1, MenuState_DigitToIndex(TOKEN_UP,    10), "TOKEN_UP -> -1");

    /* Edge: exactly at boundary */
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, MenuState_DigitToIndex(TOKEN_3, 3),  "TOKEN_3 with total=3 -> 2");
    TEST_ASSERT_EQUAL_INT_MESSAGE(-1, MenuState_DigitToIndex(TOKEN_4, 3), "TOKEN_4 with total=3 -> -1");
}

/* -------------------------------------------------------------------------- */
/* Group 5: MenuState_AbsoluteIndex                                            */
/* -------------------------------------------------------------------------- */

/* Invariants:
 *   - AbsoluteIndex = scroll + cursor, with no bounds clamping applied inside the function.
 *   - Callers are responsible for ensuring the result is within [0, total-1].
 *   - NOT tested: overflow when scroll+cursor wraps a uint8_t.                            */
static void test_absolute_index(void)
{

    MenuState_t s;

    s.scroll = 0; s.cursor = 0;
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, MenuState_AbsoluteIndex(&s), "scroll=0 cursor=0 -> 0");

    s.scroll = 3; s.cursor = 2;
    TEST_ASSERT_EQUAL_INT_MESSAGE(5, MenuState_AbsoluteIndex(&s), "scroll=3 cursor=2 -> 5");

    s.scroll = 7; s.cursor = 0;
    TEST_ASSERT_EQUAL_INT_MESSAGE(7, MenuState_AbsoluteIndex(&s), "scroll=7 cursor=0 -> 7");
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
    RUN_TEST(test_move_up);
    RUN_TEST(test_move_down);
    RUN_TEST(test_tab_move);
    RUN_TEST(test_digit_to_index);
    RUN_TEST(test_absolute_index);
    return UNITY_END();
}
