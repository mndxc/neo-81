/**
 * @file    test_calc_history.c
 * @brief   The history ring: commits, the screen-only clear, and a long run.
 */

#include "unity.h"
#include <stdio.h>
#include "calc_history.h"

static const HistoryEntry_t *newest(void)
{
    return CalcHistory_GetEntry((uint8_t)((CalcHistory_GetCount() - 1u) % HISTORY_LINE_COUNT));
}

static void commit(const char *expr, const char *result)
{
    CalcHistory_Commit(expr, result, false, 0, 0, 0);
}

static void test_commit_shows_on_screen(void)
{
    TEST_ASSERT_EQUAL_UINT8(0, CalcHistory_GetCount());
    TEST_ASSERT_EQUAL_UINT8(0, CalcHistory_GetScreenCount());
    commit("2+3", "5");
    TEST_ASSERT_EQUAL_UINT8(1, CalcHistory_GetScreenCount());
    TEST_ASSERT_EQUAL_STRING("2+3", newest()->expression);
    TEST_ASSERT_EQUAL_STRING("5", newest()->result);
}

/* CLEAR blanks the screen, but ENTRY still has the last entry (p. 1-24). */
static void test_clear_screen_keeps_last_entry(void)
{
    commit("2+3", "5");
    CalcHistory_ClearScreen();
    TEST_ASSERT_EQUAL_UINT8(0, CalcHistory_GetScreenCount());
    TEST_ASSERT_TRUE(CalcHistory_GetCount() > 0);

    char buf[MAX_EXPR_LEN];
    CalcHistory_RecallUp();
    CalcHistory_GetExprForRecall(buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("2+3", buf);

    commit("7", "7");
    TEST_ASSERT_EQUAL_UINT8(1, CalcHistory_GetScreenCount());
}

/* The commit count used to be a uint8_t that wrapped to 0 on the 256th
 * calculation, which emptied the screen and ENTRY. */
static void test_long_run_never_empties(void)
{
    char expr[16];
    for (int i = 1; i <= 1000; i++) {
        snprintf(expr, sizeof(expr), "%d", i);
        commit(expr, expr);
        TEST_ASSERT_TRUE(CalcHistory_GetCount() > 0);
        TEST_ASSERT_TRUE(CalcHistory_GetScreenCount() > 0);
        TEST_ASSERT_EQUAL_STRING(expr, newest()->expression);
    }
}

void setUp(void)    { CalcHistory_Init(); }
void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_commit_shows_on_screen);
    RUN_TEST(test_clear_screen_keeps_last_entry);
    RUN_TEST(test_long_run_never_empties);
    return UNITY_END();
}
