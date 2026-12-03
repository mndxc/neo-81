/**
 * @file    test_mode_topology.c
 * @brief   Host-compiled test: every CalcMode_t value maps to exactly one
 *          routing entry in k_route_table[] or one known_special_cases[] slot.
 *
 * Build and run:
 *   cmake -S App/Tests -B build/tests && cmake --build build/tests
 *   ./build/tests/test_mode_topology
 *
 * Returns 0 on all pass, 1 on any failure.
 *
 * What is tested:
 *   calc_mode_topology_validate() walks every CalcMode_t value [0, MODE_COUNT)
 *   and asserts each appears in exactly one of:
 *   (a) k_route_table[] — a non-fallback predicate fires when current_mode == mode, or
 *   (b) known_special_cases[] — modes intentionally handled outside per-mode dispatch.
 *
 *   Adding a new CalcMode_t value without updating either the routing table
 *   (a new pred + handler row) or known_special_cases (explicit declaration of
 *   intent) causes this test to fail — forcing the developer to declare intent.
 */

#include "unity.h"
#include <stdio.h>
#include <string.h>
#include "prgm_exec.h"
#include "calculator_core_test_stubs.h"
#include "calculator_core.h"
#include "calc_mode_topology.h"

/* -------------------------------------------------------------------------
 * External symbol definitions required by calculator_core.c under HOST_TEST.
 * Mirror test_normal_mode.c exactly so the same set of linked .c files works.
 * ---------------------------------------------------------------------- */


/* Invariants :
 *   - calc_mode_topology_validate() must return true iff every CalcMode_t value in
 *     [0, MODE_COUNT) appears in exactly one of k_route_table[] or known_special_cases[];
 *     adding a new mode without updating either table causes this test to fail.
 *   - CalcMode_IsValidTransition returns false for MODE_STO (synthetic), MODE_COUNT
 *     (sentinel), and any value >= MODE_COUNT; returns true for all real modes [0, MODE_STO).
 *   - The mode set tested is exhaustive for defined values and representative for
 *     out-of-range inputs.
 *   - NOT tested: specific topology edges (valid mode A → valid mode B); those belong
 *     in handle_normal_mode integration tests.                                          */
static void test_mode_topology(void)
{
    TEST_ASSERT_TRUE_MESSAGE(calc_mode_topology_validate(),
          "CalcMode_t — every mode in route table XOR known_special_cases, no stale entries");

    /* CalcMode_IsValidTransition: MODE_STO and MODE_COUNT are not settable */
    TEST_ASSERT_TRUE_MESSAGE(!CalcMode_IsValidTransition(MODE_STO),
          "MODE_STO is not a valid transition target");
    TEST_ASSERT_TRUE_MESSAGE(!CalcMode_IsValidTransition(MODE_COUNT),
          "MODE_COUNT sentinel is not a valid transition target");
    TEST_ASSERT_TRUE_MESSAGE(!CalcMode_IsValidTransition((CalcMode_t)(MODE_COUNT + 1)),
          "out-of-range value is not a valid transition target");

    /* All real modes (excluding synthetic/sentinel) are valid targets */
    bool all_real_modes_valid = true;
    for (int m = 0; m < (int)MODE_STO; m++) {
        if (!CalcMode_IsValidTransition((CalcMode_t)m)) {
            all_real_modes_valid = false;
        }
    }
    TEST_ASSERT_TRUE_MESSAGE(all_real_modes_valid, "all non-synthetic modes are valid transition targets");
}

void setUp(void) {}
void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_mode_topology);
    return UNITY_END();
}
