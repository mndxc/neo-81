/**
 * @file    test_error_codes.c
 * @brief   Host tests for Calc_GetErrorString() and error_offset propagation.
 *
 * Build: cmake -S App/Tests -B build/tests && cmake --build build/tests
 * Run:  ./build/tests/test_error_codes
 */

#include "unity.h"
#include <stdio.h>
#include <string.h>
#include "calc_engine.h"
#include "calc_test_ctx.h"

/* =========================================================================
 * Group 1 — Calc_GetErrorString()
 * ====================================================================== */

static void test_error_strings(void)
{
    TEST_ASSERT_TRUE_MESSAGE(strcmp(Calc_GetErrorString(CALC_OK), "") == 0,
                             "CALC_OK returns empty string");
    TEST_ASSERT_TRUE_MESSAGE(strcmp(Calc_GetErrorString(CALC_ERR_RESULT_OVERFLOW), "ERROR 01 MATH") == 0,
                             "CALC_ERR_RESULT_OVERFLOW => ERROR 01 MATH");
    TEST_ASSERT_TRUE_MESSAGE(strcmp(Calc_GetErrorString(CALC_ERR_DIV_ZERO), "ERROR 02 MATH") == 0,
                             "CALC_ERR_DIV_ZERO => ERROR 02 MATH");
    TEST_ASSERT_TRUE_MESSAGE(strcmp(Calc_GetErrorString(CALC_ERR_IMAGINARY), "ERROR 03 MATH") == 0,
                             "CALC_ERR_IMAGINARY => ERROR 03 MATH");
    TEST_ASSERT_TRUE_MESSAGE(strcmp(Calc_GetErrorString(CALC_ERR_DOMAIN), "ERROR 04 MATH") == 0,
                             "CALC_ERR_DOMAIN => ERROR 04 MATH");
    TEST_ASSERT_TRUE_MESSAGE(strcmp(Calc_GetErrorString(CALC_ERR_MATRIX_OP), "ERROR 05 MATH") == 0,
                             "CALC_ERR_MATRIX_OP => ERROR 05 MATH");
    TEST_ASSERT_TRUE_MESSAGE(strcmp(Calc_GetErrorString(CALC_ERR_SYNTAX), "ERROR 06 SYNTAX") == 0,
                             "CALC_ERR_SYNTAX => ERROR 06 SYNTAX");
    TEST_ASSERT_TRUE_MESSAGE(strcmp(Calc_GetErrorString(CALC_ERR_OVERFLOW), "ERROR 07 MEMORY") == 0,
                             "CALC_ERR_OVERFLOW => ERROR 07 MEMORY");
    TEST_ASSERT_TRUE_MESSAGE(strcmp(Calc_GetErrorString(CALC_ERR_UNDEFINED), "ERROR 08 MEMORY") == 0,
                             "CALC_ERR_UNDEFINED => ERROR 08 MEMORY");
    TEST_ASSERT_TRUE_MESSAGE(strcmp(Calc_GetErrorString(CALC_ERR_RANGE), "ERROR 11 RANGE") == 0,
                             "CALC_ERR_RANGE => ERROR 11 RANGE");
    TEST_ASSERT_TRUE_MESSAGE(strcmp(Calc_GetErrorString(CALC_ERR_ZOOM), "ERROR 12 ZOOM") == 0,
                             "CALC_ERR_ZOOM => ERROR 12 ZOOM");
    TEST_ASSERT_TRUE_MESSAGE(strcmp(Calc_GetErrorString(CALC_ERR_BREAK), "ERROR 13 BREAK") == 0,
                             "CALC_ERR_BREAK => ERROR 13 BREAK");
    TEST_ASSERT_TRUE_MESSAGE(strcmp(Calc_GetErrorString(CALC_ERR_PRGM_NO_LABEL), "ERROR 14 PRGM") == 0,
                             "CALC_ERR_PRGM_NO_LABEL => ERROR 14 PRGM");
    TEST_ASSERT_TRUE_MESSAGE(strcmp(Calc_GetErrorString(CALC_ERR_PRGM_NESTING), "ERROR 15 PRGM") == 0,
                             "CALC_ERR_PRGM_NESTING => ERROR 15 PRGM");
    TEST_ASSERT_TRUE_MESSAGE(strcmp(Calc_GetErrorString(CALC_ERR_INVALID), "ERROR 16 INVALID") == 0,
                             "CALC_ERR_INVALID => ERROR 16 INVALID");
    TEST_ASSERT_EQUAL_STRING_MESSAGE("ERROR 18 INVALID", Calc_GetErrorString(CALC_ERR_STAT),
                                     "CALC_ERR_STAT => ERROR 18 INVALID (p. B-6)");
}

/* =========================================================================
 * Group 2 — error_offset in CalcResult_t
 * ====================================================================== */

static void test_error_offset(void)
{
    /* Successful evaluation: error_offset stays 0 */
    CalcResult_t r = eval_expr("1+2", 0.0, false, true);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_OK, "1+2 succeeds");
    TEST_ASSERT_TRUE_MESSAGE(r.error_offset == 0, "no error => offset 0");

    /* Syntax error from unknown character '@' at position 2 ("1+@") */
    r = eval_expr("1+@", 0.0, false, true);
    TEST_ASSERT_TRUE_MESSAGE(r.error != CALC_OK, "1+@ fails");
    TEST_ASSERT_TRUE_MESSAGE(r.error_offset == 2, "unknown char '@' at byte offset 2");

    /* Syntax error at start: '@' at position 0 */
    r = eval_expr("@+1", 0.0, false, true);
    TEST_ASSERT_TRUE_MESSAGE(r.error != CALC_OK, "@+1 fails");
    TEST_ASSERT_TRUE_MESSAGE(r.error_offset == 0, "unknown char '@' at byte offset 0");

    /* Empty expression: no offset info (0) */
    r = eval_expr("", 0.0, false, true);
    TEST_ASSERT_TRUE_MESSAGE(r.error != CALC_OK, "empty expression fails");
    TEST_ASSERT_TRUE_MESSAGE(r.error_offset == 0, "empty expression offset 0");

    /* A missing operand: at the token that needed it, or at the end */
    static const struct {
        const char *expr;
        uint16_t    at;
    } k_missing[] = {
        {"2+*X", 2},     /* * has no left operand */
        {"2+", 2},       /* + has no right one: the end */
        {"sin ", 4},     /* sin without its argument */
        {"(2+3))", 5},   /* ) without ( */
        {"3*()", 3},     /* nothing in the parentheses: at ) */
        {"1,2", 1},      /* a comma outside a call */
        {"Round(2,)", 8},
        {"*3", 0},
    };
    for (size_t i = 0; i < sizeof k_missing / sizeof k_missing[0]; i++) {
        r = eval_expr(k_missing[i].expr, 0.0, false, true);
        TEST_ASSERT_EQUAL_INT_MESSAGE(CALC_ERR_SYNTAX, r.error, k_missing[i].expr);
        TEST_ASSERT_EQUAL_UINT16_MESSAGE(k_missing[i].at, r.error_offset, k_missing[i].expr);
    }

    /* Division by zero: eval-time error, offset stays 0 */
    r = eval_expr("1/0", 0.0, false, true);
    TEST_ASSERT_TRUE_MESSAGE(r.error == CALC_ERR_DIV_ZERO, "1/0 => CALC_ERR_DIV_ZERO");
    TEST_ASSERT_TRUE_MESSAGE(r.error_offset == 0, "eval-time error offset is 0");
}

/* =========================================================================
 * main
 * ====================================================================== */

void setUp(void)
{
    CalcContext_Init(CalcState_Get());   /* a fresh calculator for every test */
}

void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_error_strings);
    RUN_TEST(test_error_offset);
    return UNITY_END();
}
