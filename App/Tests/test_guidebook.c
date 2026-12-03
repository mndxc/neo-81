/**
 * @file    test_guidebook.c
 * @brief   The TI-81 Guidebook's worked examples, pressed key by key.
 *
 * Each case is a key sequence exactly as the guidebook prints it and the
 * result the guidebook shows. Keys go through the real path: the physical
 * key ID into Process_Hardware_Key() (which resolves 2nd and ALPHA), the
 * keypad queue, then Execute_Token(). The check is the result line the
 * calculator would draw.
 *
 * Cases that open a menu (MATH, TEST) are marked `needs_menu` and reported as
 * ignored until the menu logic runs on the host (ROADMAP refactor step 5).
 */

#include "unity.h"
#include <stdio.h>
#include <string.h>
#include "prgm_exec.h"
#include "calculator_core_test_stubs.h"
#include "calculator_core.h"
#include "platform_test.h"
#include "calc_test_ctx.h"

extern const KeyDefinition_t TI81_LookupTable[];
extern const uint32_t TI81_LookupTable_Size;

/* -------------------------------------------------------------------------
 * Key names → the key whose unshifted token matches
 * ---------------------------------------------------------------------- */

static const struct { const char *name; Token_t token; } k_keys[] = {
    { "0", TOKEN_0 }, { "1", TOKEN_1 }, { "2", TOKEN_2 }, { "3", TOKEN_3 },
    { "4", TOKEN_4 }, { "5", TOKEN_5 }, { "6", TOKEN_6 }, { "7", TOKEN_7 },
    { "8", TOKEN_8 }, { "9", TOKEN_9 }, { ".", TOKEN_DECIMAL }, { "(-)", TOKEN_NEG },
    { "+", TOKEN_ADD }, { "-", TOKEN_SUB }, { "*", TOKEN_MULT }, { "/", TOKEN_DIV },
    { "^", TOKEN_POWER }, { "(", TOKEN_L_PAR }, { ")", TOKEN_R_PAR },
    { "x^2", TOKEN_SQUARE }, { "x^-1", TOKEN_X_INV },
    { "SIN", TOKEN_SIN }, { "COS", TOKEN_COS }, { "TAN", TOKEN_TAN },
    { "LOG", TOKEN_LOG }, { "LN", TOKEN_LN }, { "EE", TOKEN_EE },
    { "STO", TOKEN_STO }, { "ENTER", TOKEN_ENTER }, { "CLEAR", TOKEN_CLEAR },
    { "2nd", TOKEN_2ND }, { "ALPHA", TOKEN_ALPHA }, { "MATH", TOKEN_MATH },
    { "LEFT", TOKEN_LEFT }, { "RIGHT", TOKEN_RIGHT }, { "UP", TOKEN_UP }, { "DOWN", TOKEN_DOWN },
};

static uint8_t key_id_for(const char *name)
{
    for (size_t i = 0; i < sizeof(k_keys) / sizeof(k_keys[0]); i++) {
        if (strcmp(k_keys[i].name, name) != 0) continue;
        for (uint32_t id = 1; id < TI81_LookupTable_Size; id++)
            if (TI81_LookupTable[id].normal == k_keys[i].token) return (uint8_t)id;
    }
    return 0;
}

/* Press each space-separated key, running every token the keypad queues. */
static void press(const char *keys)
{
    char buf[160];
    snprintf(buf, sizeof(buf), "%s", keys);
    for (char *k = strtok(buf, " "); k != NULL; k = strtok(NULL, " ")) {
        uint8_t id = key_id_for(k);
        if (id == 0) TEST_FAIL_MESSAGE(k);   /* unknown key name in the table */
        Process_Hardware_Key(id);
        Token_t t;
        while (PlatformTest_PopToken(&t)) Execute_Token(t);
    }
}

/* The result line of the most recent entry on the home screen. */
static const char *last_result(void)
{
    uint8_t n = CalcHistory_GetCount();
    return (n == 0) ? "" : CalcHistory_GetEntry((uint8_t)(n - 1))->result;
}

/* -------------------------------------------------------------------------
 * The examples
 * ---------------------------------------------------------------------- */

typedef struct {
    const char *page;    /* guidebook page */
    const char *keys;    /* as printed, one key per word */
    const char *shown;   /* the result the guidebook shows */
    bool        needs_menu;
} GuidebookCase_t;

static const GuidebookCase_t k_cases[] = {
    { "1-10", "3 . 7 6 / ( (-) 7 . 9 + 2nd x^2 5 ) + 2 LOG 4 5 ENTER", "2.642575252", false },
    { "2-2",  "7 5 - 1 2 * 2 ENTER",              "51", false },
    { "2-2",  "6 x^2 ENTER",                      "36", false },
    { "2-2",  "2nd x^2 1 6 ENTER",                "4", false },
    { "2-2",  "4 x^-1 ENTER",                     ".25", false },
    { "2-2",  "2 ^ 5 ENTER",                      "32", false },
    { "2-2",  "3 2 ^ ( 1 / 5 ) ENTER",            "2", false },
    { "2-2",  "SIN 2nd ^ ENTER",                  "0", false },
    { "2-2",  "2nd SIN 1 ENTER",                  "1.570796327", false },
    { "2-2",  "LN 1 ENTER",                       "0", false },
    { "2-2",  "2nd LN 0 ENTER",                   "1", false },
    { "2-2",  "2nd x^-1 (-) 1 . 2 ENTER",         "1.2", false },
    { "2-4",  "5 MATH 3 ENTER",                   "125",         true },
    { "2-4",  "MATH 4 1 2 5 ENTER",               "5",           true },
    { "2-4",  "6 MATH 5 ENTER",                   "720",         true },
    { "2-4",  "SIN 4 5 MATH 6 ENTER",             ".7071067812", true },
    { "2-4",  "SIN 2 MATH 7 ENTER",               ".9092974268", true },
    { "2-6",  "MATH RIGHT 1 (-) 2 3 . 4 5 ALPHA . 1 ) ENTER", "-23.5", true },
    { "2-6",  "MATH RIGHT 2 (-) 2 3 . 4 5 ENTER", "-23",         true },
    { "2-6",  "MATH RIGHT 3 (-) 2 3 . 4 5 ENTER", "-.45",        true },
    { "2-6",  "MATH RIGHT 4 (-) 2 3 . 4 5 ENTER", "-24",         true },
    { "2-7",  "MATH RIGHT RIGHT 1 . 5 ENTER",     ".5210953055", true },
    { "2-7",  "MATH RIGHT RIGHT 2 . 5 ENTER",     "1.127625965", true },
    { "2-7",  "MATH RIGHT RIGHT 3 . 5 ENTER",     ".4621171573", true },
    { "2-7",  "MATH RIGHT RIGHT 4 5 ENTER",       "2.312438341", true },
    { "2-7",  "MATH RIGHT RIGHT 5 5 ENTER",       "2.29243167",  true },
    { "2-7",  "MATH RIGHT RIGHT 6 . 5 ENTER",     ".5493061443", true },
    { "2-8",  "4 MATH LEFT 2 3 ENTER",            "24",          true },
    { "2-8",  "4 MATH LEFT 3 3 ENTER",            "4",           true },
};

static void run_case(const GuidebookCase_t *c)
{
    char msg[200];
    snprintf(msg, sizeof(msg), "p. %s: %s", c->page, c->keys);
    press(c->keys);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(c->shown, last_result(), msg);
}

static void test_guidebook_examples(void)
{
    for (size_t i = 0; i < sizeof(k_cases) / sizeof(k_cases[0]); i++) {
        if (k_cases[i].needs_menu) continue;
        CalcHistory_Init();
        run_case(&k_cases[i]);
    }
}

static void test_guidebook_menu_examples(void)
{
    int pending = 0;
    for (size_t i = 0; i < sizeof(k_cases) / sizeof(k_cases[0]); i++)
        if (k_cases[i].needs_menu) pending++;
    char msg[96];
    snprintf(msg, sizeof(msg), "%d menu examples wait for the menu logic on the host", pending);
    TEST_IGNORE_MESSAGE(msg);
}

/* Fresh calculator in the guidebook's default MODE: Normal, Float, Radian. */
void setUp(void)
{
    Calc_SetMode(MODE_NORMAL);
    Calc_SetReturnMode(MODE_NORMAL);
    CalcState_Get()->degrees = false;
    CalcState_Get()->decimal_mode = 0;
    CalcState_Get()->notation = 0;
    Calc_ResetInputState();
    CalcHistory_Init();
    PlatformTest_Reset();
}

void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_guidebook_examples);
    RUN_TEST(test_guidebook_menu_examples);
    return UNITY_END();
}
