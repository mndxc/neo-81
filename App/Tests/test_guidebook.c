/**
 * @file    test_guidebook.c
 * @brief   The TI-81 Guidebook's worked examples, pressed key by key.
 *
 * Each case is a key sequence exactly as the guidebook prints it and the
 * result the guidebook shows. The whole calculator runs (ui_test.h): keys go
 * through Dispatch_HardwareKey(), menus open and draw, and the check is the
 * result line on the home screen.
 */

#include "unity.h"
#include <stdio.h>
#include "ui_test.h"

/* -------------------------------------------------------------------------
 * The examples
 * ---------------------------------------------------------------------- */

typedef struct {
    const char *page;    /* guidebook page */
    const char *keys;    /* as printed, one key per word */
    const char *shown;   /* the result the guidebook shows */
} GuidebookCase_t;

static const GuidebookCase_t k_cases[] = {
    { "1-10", "3 . 7 6 / ( (-) 7 . 9 + 2nd x^2 5 ) + 2 LOG 4 5 ENTER", "2.642575252" },
    { "2-2",  "7 5 - 1 2 * 2 ENTER",              "51" },
    { "2-2",  "6 x^2 ENTER",                      "36" },
    { "2-2",  "2nd x^2 1 6 ENTER",                "4" },
    { "2-2",  "4 x^-1 ENTER",                     ".25" },
    { "2-2",  "2 ^ 5 ENTER",                      "32" },
    { "2-2",  "3 2 ^ ( 1 / 5 ) ENTER",            "2" },
    { "2-2",  "SIN 2nd ^ ENTER",                  "0" },
    { "2-2",  "2nd SIN 1 ENTER",                  "1.570796327" },
    { "2-2",  "LN 1 ENTER",                       "0" },
    { "2-2",  "2nd LN 0 ENTER",                   "1" },
    { "2-2",  "2nd x^-1 (-) 1 . 2 ENTER",         "1.2" },
    { "2-4",  "5 MATH 3 ENTER",                   "125" },
    { "2-4",  "MATH 4 1 2 5 ENTER",               "5" },
    { "2-4",  "6 MATH 5 ENTER",                   "720" },
    { "2-4",  "SIN 4 5 MATH 6 ENTER",             ".7071067812" },
    { "2-4",  "SIN 2 MATH 7 ENTER",               ".9092974268" },
    { "2-6",  "MATH RIGHT 1 (-) 2 3 . 4 5 ALPHA . 1 ) ENTER", "-23.5" },
    { "2-6",  "MATH RIGHT 2 (-) 2 3 . 4 5 ENTER", "-23" },
    { "2-6",  "MATH RIGHT 3 (-) 2 3 . 4 5 ENTER", "-.45" },
    { "2-6",  "MATH RIGHT 4 (-) 2 3 . 4 5 ENTER", "-24" },
    { "2-7",  "MATH RIGHT RIGHT 1 . 5 ENTER",     ".5210953055" },
    { "2-7",  "MATH RIGHT RIGHT 2 . 5 ENTER",     "1.127625965" },
    { "2-7",  "MATH RIGHT RIGHT 3 . 5 ENTER",     ".4621171573" },
    { "2-7",  "MATH RIGHT RIGHT 4 5 ENTER",       "2.312438341" },
    { "2-7",  "MATH RIGHT RIGHT 5 5 ENTER",       "2.29243167" },
    { "2-7",  "MATH RIGHT RIGHT 6 . 5 ENTER",     ".5493061443" },
    { "2-8",  "4 MATH LEFT 2 3 ENTER",            "24" },
    { "2-8",  "4 MATH LEFT 3 3 ENTER",            "4" },
};

static void run_case(const GuidebookCase_t *c)
{
    char msg[200];
    snprintf(msg, sizeof(msg), "p. %s: %s", c->page, c->keys);
    UiTest_Start();
    UiTest_Press(c->keys);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(c->shown, UiTest_LastResult(), msg);
}

static void test_guidebook_examples(void)
{
    for (size_t i = 0; i < sizeof(k_cases) / sizeof(k_cases[0]); i++) run_case(&k_cases[i]);
}

void setUp(void)    {}
void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_guidebook_examples);
    return UNITY_END();
}
