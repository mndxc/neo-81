/**
 * @file    test_persist_roundtrip.c
 * @brief   Host-side tests for PersistBlock_t serialization and validation.
 *
 * Verifies that:
 *  - Persist_Checksum produces a stable, deterministic result.
 *  - A well-formed block (correct magic, version, checksum) passes
 *    Persist_Validate.
 *  - Corrupting any single field causes Persist_Validate to return false.
 *  - Field values survive the round-trip (set → read back).
 *  - The whole calculator survives a power cycle: state changed through the
 *    keys and accessors, saved, wiped, loaded and applied comes back; RESET
 *    restores the guidebook's defaults (p. 1-28).
 *
 * Runs against the whole calculator (neo81_app), headless.
 */

#include "unity.h"
#include "persist.h"
#include "crc32.h"
#include "calc_engine.h"
#include "calc_state.h"
#include "graph.h"
#include "ui_mode.h"
#include "ui_test.h"
#include "calc_test_ctx.h"
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

/* -------------------------------------------------------------------------- */
/* Helper: fill a PersistBlock_t with known non-zero values.                   */
/* -------------------------------------------------------------------------- */

static void fill_block(PersistBlock_t *b)
{
    memset(b, 0, sizeof(*b));
    b->magic      = PERSIST_MAGIC;
    b->version    = PERSIST_VERSION;
    b->graph_ver  = GRAPH_PERSIST_VERSION;
    b->stat_ver   = STAT_PERSIST_VERSION;
    b->matrix_ver = MATRIX_PERSIST_VERSION;
    b->prgm_ver   = PRGM_PERSIST_VERSION;
    b->mode_ver   = MODE_PERSIST_VERSION;

    /* Variables A–Z: A=1.0, B=2.0, … Z=26.0 */
    for (int i = 0; i < 26; i++)
        b->calc_variables[i] = (double)(i + 1);

    b->ans = 42.5;

    /* MODE section: Float(0), Degree(1), etc. */
    b->mode.committed[0] = 0;  /* Normal */
    b->mode.committed[1] = 0;  /* Float */
    b->mode.committed[2] = 1;  /* Degree */
    b->mode.committed[6] = 1;  /* Grid on (stored in committed for MODE row 6) */
    b->mode.grid_on      = 1;

    /* Graph section */
    b->graph.zoom_x_fact = 4.0;
    b->graph.zoom_y_fact = 4.0;

    strncpy(b->graph.equations[0], "sin(X)", 63);
    strncpy(b->graph.equations[1], "cos(X)", 63);

    b->graph.x_min = -10.0;
    b->graph.x_max = 10.0;
    b->graph.y_min = -6.5;
    b->graph.y_max = 6.5;
    b->graph.x_scl = 1.0;
    b->graph.y_scl = 1.0;
    b->graph.x_res = 1.0;

    /* Matrix section: [A] 2×2 identity, [B] 3×3 sequential, [C] 1×1 */
    b->matrix.rows[0]    = 2;
    b->matrix.cols[0]    = 2;
    b->matrix.data[0][0] = 1.0;
    b->matrix.data[0][1] = 0.0;
    b->matrix.data[0][2] = 0.0;
    b->matrix.data[0][3] = 1.0;

    b->matrix.rows[1] = 3;
    b->matrix.cols[1] = 3;
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++)
            b->matrix.data[1][r * CALC_MATRIX_MAX_DIM + c] = (double)(r * 3 + c + 1);

    b->matrix.rows[2]    = 1;
    b->matrix.cols[2]    = 1;
    b->matrix.data[2][0] = 7.0;

    /* Stamp checksum last */
    b->checksum = Persist_Checksum(b);
}

/* -------------------------------------------------------------------------- */
/* Group 1: Checksum stability                                                  */
/* -------------------------------------------------------------------------- */

static void test_checksum_stability(void)
{
    PersistBlock_t b;
    fill_block(&b);
    uint32_t c1 = Persist_Checksum(&b);
    uint32_t c2 = Persist_Checksum(&b);
    TEST_ASSERT_EQUAL_INT_MESSAGE(c2, c1, "checksum is deterministic");

    /* Changing one field changes the checksum */
    double old  = b.ans;
    b.ans       = old + 1.0;
    uint32_t c3 = Persist_Checksum(&b);
    TEST_ASSERT_FALSE_MESSAGE(c3 == c1, "checksum changes when ans changes");
    b.ans = old;  /* restore */
}

/* -------------------------------------------------------------------------- */
/* Group 2: Persist_Validate — valid block                                     */
/* -------------------------------------------------------------------------- */

static void test_validate_valid(void)
{
    PersistBlock_t b;
    fill_block(&b);
    TEST_ASSERT_TRUE_MESSAGE(Persist_Validate(&b), "valid block passes");

    /* Re-validate after reading back via a memcpy (simulates load) */
    PersistBlock_t copy;
    memcpy(&copy, &b, sizeof(b));
    TEST_ASSERT_TRUE_MESSAGE(Persist_Validate(&copy), "memcpy'd block passes");
}

/* -------------------------------------------------------------------------- */
/* Group 3: Persist_Validate — invalid blocks                                  */
/* -------------------------------------------------------------------------- */

static void test_validate_invalid(void)
{
    PersistBlock_t b;

    /* Wrong magic */
    fill_block(&b);
    b.magic = 0xDEADBEEFU;
    TEST_ASSERT_FALSE_MESSAGE(Persist_Validate(&b), "wrong magic fails");

    /* Wrong version */
    fill_block(&b);
    b.version = PERSIST_VERSION + 1;
    TEST_ASSERT_FALSE_MESSAGE(Persist_Validate(&b), "wrong version fails");

    /* Corrupt one variable byte (flip low bit of CalcState_Get()->vars[0]) */
    fill_block(&b);
    ((uint8_t *)&b.calc_variables[0])[0] ^= 0x01;
    TEST_ASSERT_FALSE_MESSAGE(Persist_Validate(&b), "corrupted variable fails checksum");

    /* Corrupt equation string */
    fill_block(&b);
    b.graph.equations[0][0] ^= 0x01;
    TEST_ASSERT_FALSE_MESSAGE(Persist_Validate(&b), "corrupted equation fails checksum");

    /* All-zeros block (blank FLASH simulation) */
    memset(&b, 0, sizeof(b));
    TEST_ASSERT_FALSE_MESSAGE(Persist_Validate(&b), "blank block fails");

    /* All-0xFF block (erased FLASH) */
    memset(&b, 0xFF, sizeof(b));
    TEST_ASSERT_FALSE_MESSAGE(Persist_Validate(&b), "erased FLASH block fails");
}

/* -------------------------------------------------------------------------- */
/* Group 4: Field round-trip — read back what was written                      */
/* -------------------------------------------------------------------------- */

static void test_field_roundtrip(void)
{
    PersistBlock_t b;
    fill_block(&b);
    TEST_ASSERT_TRUE_MESSAGE(Persist_Validate(&b), "block validates before field checks");

    /* Variables */
    for (int i = 0; i < 26; i++) {
        /* Compare as bit patterns to avoid double == warning */
        TEST_ASSERT_TRUE_MESSAGE(b.calc_variables[i] == (double)(i + 1), "variable round-trip");
    }

    /* ANS */
    {
        TEST_ASSERT_TRUE_MESSAGE(b.ans == 42.5, "ans round-trip");
    }

    /* MODE section */
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, b.mode.committed[2], "mode.committed[2] (Degree)");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, b.mode.committed[6], "mode.committed[6] (Grid on)");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, b.mode.grid_on, "mode.grid_on");

    /* Graph section */
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, strcmp(b.graph.equations[0], "sin(X)"), "graph.equations[0]");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, strcmp(b.graph.equations[1], "cos(X)"), "graph.equations[1]");

    /* Matrix section */
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, b.matrix.rows[0], "matrix.rows[0]");
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, b.matrix.cols[0], "matrix.cols[0]");
    TEST_ASSERT_EQUAL_INT_MESSAGE(3, b.matrix.rows[1], "matrix.rows[1]");
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, b.matrix.rows[2], "matrix.rows[2]");

    /* Matrix [A] identity values */
    {
        double v;
        memcpy(&v, &b.matrix.data[0][0], sizeof v);
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, (int)v, "matrix.data[0][0][0] = 1 (identity)");
        memcpy(&v, &b.matrix.data[0][3], sizeof v);
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, (int)v, "matrix.data[0][1][1] = 1 (identity)");
        memcpy(&v, &b.matrix.data[0][1], sizeof v);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, (int)v, "matrix.data[0][0][1] = 0 (identity)");
    }
}

/* -------------------------------------------------------------------------- */
/* Group 5: Size and alignment assertions                                       */
/* -------------------------------------------------------------------------- */

static void test_block_properties(void)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, sizeof(PersistBlock_t) % 8, "PersistBlock_t size multiple of 8");
    /* Saved with a static buffer, but keep it well inside one 16 KB sector
     * so the H743 port has room to choose. */
    TEST_ASSERT_TRUE_MESSAGE(sizeof(PersistBlock_t) <= 8192, "PersistBlock_t fits in 8 KB");

    /* Standard CRC-32 check value */
    TEST_ASSERT_TRUE_MESSAGE(Crc32_Compute("123456789", 9) == 0xCBF43926u, "CRC-32 check value");
}

/* Every single-bit flip anywhere in the checked bytes must fail validation.
 * (The old XOR checksum missed two flips of the same bit in different words.) */
static void test_every_bit_flip_detected(void)
{
    static PersistBlock_t b;
    fill_block(&b);
    uint8_t *bytes  = (uint8_t *)&b;
    size_t   n      = offsetof(PersistBlock_t, checksum);
    int      missed = 0;
    for (size_t i = 0; i < n; i++) {
        uint8_t bit = (uint8_t)(1u << (i % 8));
        bytes[i] ^= bit;
        if (Persist_Validate(&b)) missed++;
        bytes[i] ^= bit;
    }
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, missed, "no undetected single-bit flips");

    /* Two flips of the same bit, 4 bytes apart: invisible to an XOR of words */
    bytes[100] ^= 0x01;
    bytes[104] ^= 0x01;
    TEST_ASSERT_FALSE_MESSAGE(Persist_Validate(&b), "paired same-bit flips detected");
}

/* A save cut off by power loss leaves the rest of the sector erased (0xFF).
 * Every possible cut point must be rejected, and so must a block written by
 * the previous firmware (version 9, float numbers, XOR checksum). */
static void test_interrupted_and_old_saves_rejected(void)
{
    static PersistBlock_t good, b;
    fill_block(&good);
    TEST_ASSERT_TRUE(Persist_Validate(&good));

    int accepted = 0;
    /* FLASH is written a word at a time; a cut after the checksum loses only
     * the unused tail pad, so the block is complete */
    for (size_t cut = 0; cut <= offsetof(PersistBlock_t, checksum); cut += 4) {
        memset(&b, 0xFF, sizeof(b));
        memcpy(&b, &good, cut);
        if (Persist_Validate(&b)) accepted++;
    }
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, accepted, "no partially written block is accepted");

    b          = good;
    b.version  = 9;
    b.checksum = Persist_Checksum(&b);
    TEST_ASSERT_FALSE_MESSAGE(Persist_Validate(&b), "version 9 block rejected");
}

/* -------------------------------------------------------------------------- */
/* The whole calculator: save, power cycle, load                              */
/* -------------------------------------------------------------------------- */

static void test_state_survives_power_cycle(void)
{
    UiTest_Press("3 . 5 STO MATH ENTER");        /* 3.5->A */
    UiTest_Press("MODE RIGHT ENTER CLEAR");      /* Sci */
    strcpy(Graph_GetEquationBuf(0), "X^2");
    Graph_SetWindow(-5, 5, -2, 8, 1, 1, 1);
    CalcMatrix_t *b = &CalcState_Get()->matrices[1];
    b->rows         = 2;
    b->cols         = 2;
    b->data[1][1]   = 7.0;
    TEST_ASSERT_EQUAL_INT(1, CalcState_Get()->notation);

    static PersistBlock_t block;
    Persist_BuildBlock(&block);
    TEST_ASSERT_TRUE(Persist_Save(&block));

    /* Power off: the live state is gone */
    CalcState_Get()->vars[0]  = 0;
    CalcState_Get()->notation = 0;
    UiMode_SetRow(0, 0);
    Graph_GetEquationBuf(0)[0] = '\0';
    Graph_SetWindow(-10, 10, -10, 10, 1, 1, 1);
    b->rows       = 0;
    b->cols       = 0;
    b->data[1][1] = 0;

    const PersistBlock_t *saved = Persist_Load();
    TEST_ASSERT_NOT_NULL(saved);
    Persist_ApplyBlock(saved);

    TEST_ASSERT_EQUAL_DOUBLE(3.5, CalcState_Get()->vars[0]);
    TEST_ASSERT_EQUAL_INT(1, CalcState_Get()->notation);
    uint8_t rows[MODE_ROW_COUNT];
    UiMode_GetCommittedArray(rows, MODE_ROW_COUNT);
    TEST_ASSERT_EQUAL_INT(1, rows[0]);
    TEST_ASSERT_EQUAL_STRING("X^2", Graph_GetState()->equations[0]);
    TEST_ASSERT_EQUAL_DOUBLE(-5.0, Graph_GetState()->x_min);
    TEST_ASSERT_EQUAL_DOUBLE(8.0, Graph_GetState()->y_max);
    TEST_ASSERT_EQUAL_INT(2, b->rows);
    TEST_ASSERT_EQUAL_DOUBLE(7.0, b->data[1][1]);
}

/* Param mode, its equations and Grid On survive a power cycle too (MODE p. 1-16,
 * parametric Y= p. 4-2): with any of them left out of the save or the restore,
 * the calculator wakes in Function mode or with the pairs blank. */
static void test_param_and_grid_survive_power_cycle(void)
{
    UiTest_Press("MODE DOWN DOWN DOWN RIGHT ENTER 2nd CLEAR");                  /* Param */
    UiTest_Press("MODE DOWN DOWN DOWN DOWN DOWN DOWN RIGHT ENTER 2nd CLEAR");   /* Grid On */
    TEST_ASSERT_TRUE_MESSAGE(Graph_GetState()->param_mode, "MODE selects Param");
    TEST_ASSERT_TRUE_MESSAGE(Graph_GetState()->grid_on, "MODE selects Grid On");
    strcpy(Graph_GetParamEquationXBuf(1), "2cos T");
    strcpy(Graph_GetParamEquationYBuf(1), "3sin T");

    static PersistBlock_t block;
    Persist_BuildBlock(&block);
    TEST_ASSERT_TRUE(Persist_Save(&block));

    /* Power off: the live state is gone */
    Graph_GetParamEquationXBuf(1)[0] = '\0';
    Graph_GetParamEquationYBuf(1)[0] = '\0';
    Graph_SetParamMode(false);
    Graph_SetGridOn(false);
    UiMode_SetRow(3, 0);
    UiMode_SetRow(6, 0);

    const PersistBlock_t *saved = Persist_Load();
    TEST_ASSERT_NOT_NULL(saved);
    Persist_ApplyBlock(saved);

    TEST_ASSERT_TRUE_MESSAGE(Graph_GetState()->param_mode, "Param mode");
    TEST_ASSERT_TRUE_MESSAGE(Graph_GetState()->grid_on, "Grid On");
    TEST_ASSERT_EQUAL_STRING("2cos T", Graph_GetParamEquationXBuf(1));
    TEST_ASSERT_EQUAL_STRING("3sin T", Graph_GetParamEquationYBuf(1));
    uint8_t rows[MODE_ROW_COUNT];
    UiMode_GetCommittedArray(rows, MODE_ROW_COUNT);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, rows[3], "MODE's fourth row shows Param");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, rows[4], "the row below is untouched");

    /* Back to Function, Grid Off for the tests after this one */
    UiTest_Press("MODE DOWN DOWN DOWN LEFT ENTER 2nd CLEAR");
    UiTest_Press("MODE DOWN DOWN DOWN DOWN DOWN DOWN LEFT ENTER 2nd CLEAR");
    TEST_ASSERT_FALSE(Graph_GetState()->param_mode);
    TEST_ASSERT_FALSE(Graph_GetState()->grid_on);
}

/* RESET (guidebook p. 1-28): variables 0, MODE all first column (Radian),
 * the standard RANGE, and the defaults saved so they survive a power cycle. */
static void test_reset_restores_defaults(void)
{
    CalcState_Get()->vars[25] = 9.0;
    UiMode_SetRow(2, 1);
    CalcState_Get()->degrees = true;
    Graph_SetWindow(-1, 1, -1, 1, 1, 1, 1);

    Persist_Reset();

    TEST_ASSERT_EQUAL_DOUBLE(0.0, CalcState_Get()->vars[25]);
    TEST_ASSERT_FALSE(CalcState_Get()->degrees);
    TEST_ASSERT_EQUAL_DOUBLE(-10.0, Graph_GetState()->x_min);
    TEST_ASSERT_EQUAL_DOUBLE(10.0, Graph_GetState()->y_max);
    const PersistBlock_t *saved = Persist_Load();
    TEST_ASSERT_NOT_NULL(saved);
    TEST_ASSERT_EQUAL_DOUBLE(-10.0, saved->graph.x_min);
}

/* -------------------------------------------------------------------------- */
/* main                                                                         */
/* -------------------------------------------------------------------------- */

void setUp(void)
{
    static bool booted;
    if (!booted) {
        UiTest_Start();
        booted = true;
    }
}

void tearDown(void) {}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_checksum_stability);
    RUN_TEST(test_validate_valid);
    RUN_TEST(test_validate_invalid);
    RUN_TEST(test_field_roundtrip);
    RUN_TEST(test_block_properties);
    RUN_TEST(test_every_bit_flip_detected);
    RUN_TEST(test_interrupted_and_old_saves_rejected);
    RUN_TEST(test_state_survives_power_cycle);
    RUN_TEST(test_param_and_grid_survive_power_cycle);
    RUN_TEST(test_reset_restores_defaults);
    return UNITY_END();
}
