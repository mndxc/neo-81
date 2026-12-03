/**
 * @file    test_prgm_cmd_table.c
 * @brief   Host-compiled test: validate cmd_table[] prefix ordering in prgm_exec.c.
 *
 * Build and run:
 *   cmake -S App/Tests -B App/Tests/build && cmake --build App/Tests/build
 *   ./App/Tests/build/test_prgm_cmd_table
 *
 * Returns 0 on all pass, 1 on any failure.
 *
 * What is tested:
 *   prgm_exec.c dispatches program lines via a linear scan of cmd_table[].
 *   Non-exact entries use strncmp prefix matching, so a shorter non-exact
 *   prefix appearing before a longer prefix it starts with would silently
 *   shadow the later entry (the longer command would never be reached).
 *   Prgm_CmdTableValidate() checks every (i, j) pair where i < j and
 *   entry i is non-exact; it fails if cmd_table[i].prefix is a prefix of
 *   cmd_table[j].prefix.
 */

#include "unity.h"
#include <stdio.h>
#include <string.h>
#include "prgm_exec.h"
#include "prgm_exec_test_stubs.h"

/* The globals prgm_exec.c needs on the host live in prgm_test_globals.c. */

static void test_cmd_table_prefix_order(void)
{
    /* T1-A: no non-exact prefix in cmd_table[] may shadow a later entry */
    TEST_ASSERT_TRUE_MESSAGE(Prgm_CmdTableValidate(),
          "cmd_table[] — no non-exact prefix shadows a later entry");
}

void setUp(void) {}
void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_cmd_table_prefix_order);
    return UNITY_END();
}
