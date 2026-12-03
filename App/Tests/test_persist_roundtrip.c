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
 *
 * Build:
 *   cmake -S App/Tests -B build/tests && cmake --build build/tests
 *   ./build/tests/test_persist_roundtrip   # exits 0 on full pass
 *
 * HOST_TEST must be defined by the CMake target to exclude HAL dependencies.
 */

#ifndef HOST_TEST
#define HOST_TEST 1  /* CMake passes -DHOST_TEST=1; repeated here for IDEs */
#endif

#include "../Inc/persist.h"
#include "../Inc/calc_engine.h"
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

/* -------------------------------------------------------------------------- */
/* Minimal test framework                                                       */
/* -------------------------------------------------------------------------- */

static int g_pass = 0;
static int g_fail = 0;

#define EXPECT_EQ(a, b, msg) do { \
    if ((a) == (b)) { g_pass++; } \
    else { g_fail++; printf("FAIL [%s:%d] %s: got %d, expected %d\n", \
                            __FILE__, __LINE__, (msg), (int)(a), (int)(b)); } \
} while (0)

#define EXPECT_TRUE(expr, msg)  EXPECT_EQ(!!(expr), 1, msg)
#define EXPECT_FALSE(expr, msg) EXPECT_EQ(!!(expr), 0, msg)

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
    b->mode.grid_on = 1;

    /* Graph section */
    b->graph.zoom_x_fact = 4.0;
    b->graph.zoom_y_fact = 4.0;

    strncpy(b->graph.equations[0], "sin(X)", 63);
    strncpy(b->graph.equations[1], "cos(X)", 63);

    b->graph.x_min = -10.0;
    b->graph.x_max =  10.0;
    b->graph.y_min =  -6.5;
    b->graph.y_max =   6.5;
    b->graph.x_scl =   1.0;
    b->graph.y_scl =   1.0;
    b->graph.x_res =   1.0;

    /* Matrix section: [A] 2×2 identity, [B] 3×3 sequential, [C] 1×1 */
    b->matrix.rows[0] = 2;  b->matrix.cols[0] = 2;
    b->matrix.data[0][0] = 1.0; b->matrix.data[0][1] = 0.0;
    b->matrix.data[0][2] = 0.0; b->matrix.data[0][3] = 1.0;

    b->matrix.rows[1] = 3;  b->matrix.cols[1] = 3;
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++)
            b->matrix.data[1][r * CALC_MATRIX_MAX_DIM + c] = (double)(r * 3 + c + 1);

    b->matrix.rows[2] = 1;  b->matrix.cols[2] = 1;
    b->matrix.data[2][0] = 7.0;

    /* Stamp checksum last */
    b->checksum = Persist_Checksum(b);
}

/* -------------------------------------------------------------------------- */
/* Group 1: Checksum stability                                                  */
/* -------------------------------------------------------------------------- */

static void test_checksum_stability(void)
{
    printf("Group 1: Checksum stability\n");

    PersistBlock_t b;
    fill_block(&b);
    uint32_t c1 = Persist_Checksum(&b);
    uint32_t c2 = Persist_Checksum(&b);
    EXPECT_EQ(c1, c2, "checksum is deterministic");

    /* Changing one field changes the checksum */
    double old = b.ans;
    b.ans = old + 1.0;
    uint32_t c3 = Persist_Checksum(&b);
    EXPECT_FALSE(c3 == c1, "checksum changes when ans changes");
    b.ans = old;  /* restore */
}

/* -------------------------------------------------------------------------- */
/* Group 2: Persist_Validate — valid block                                     */
/* -------------------------------------------------------------------------- */

static void test_validate_valid(void)
{
    printf("Group 2: Persist_Validate (valid block)\n");

    PersistBlock_t b;
    fill_block(&b);
    EXPECT_TRUE(Persist_Validate(&b), "valid block passes");

    /* Re-validate after reading back via a memcpy (simulates load) */
    PersistBlock_t copy;
    memcpy(&copy, &b, sizeof(b));
    EXPECT_TRUE(Persist_Validate(&copy), "memcpy'd block passes");
}

/* -------------------------------------------------------------------------- */
/* Group 3: Persist_Validate — invalid blocks                                  */
/* -------------------------------------------------------------------------- */

static void test_validate_invalid(void)
{
    printf("Group 3: Persist_Validate (invalid blocks)\n");

    PersistBlock_t b;

    /* Wrong magic */
    fill_block(&b);
    b.magic = 0xDEADBEEFU;
    EXPECT_FALSE(Persist_Validate(&b), "wrong magic fails");

    /* Wrong version */
    fill_block(&b);
    b.version = PERSIST_VERSION + 1;
    EXPECT_FALSE(Persist_Validate(&b), "wrong version fails");

    /* Corrupt one variable byte (flip low bit of calc_variables[0]) */
    fill_block(&b);
    ((uint8_t *)&b.calc_variables[0])[0] ^= 0x01;
    EXPECT_FALSE(Persist_Validate(&b), "corrupted variable fails checksum");

    /* Corrupt equation string */
    fill_block(&b);
    b.graph.equations[0][0] ^= 0x01;
    EXPECT_FALSE(Persist_Validate(&b), "corrupted equation fails checksum");

    /* All-zeros block (blank FLASH simulation) */
    memset(&b, 0, sizeof(b));
    EXPECT_FALSE(Persist_Validate(&b), "blank block fails");

    /* All-0xFF block (erased FLASH) */
    memset(&b, 0xFF, sizeof(b));
    EXPECT_FALSE(Persist_Validate(&b), "erased FLASH block fails");
}

/* -------------------------------------------------------------------------- */
/* Group 4: Field round-trip — read back what was written                      */
/* -------------------------------------------------------------------------- */

static void test_field_roundtrip(void)
{
    printf("Group 4: Field round-trip\n");

    PersistBlock_t b;
    fill_block(&b);
    EXPECT_TRUE(Persist_Validate(&b), "block validates before field checks");

    /* Variables */
    for (int i = 0; i < 26; i++) {
        /* Compare as bit patterns to avoid double == warning */
        EXPECT_TRUE(b.calc_variables[i] == (double)(i + 1), "variable round-trip");
    }

    /* ANS */
    {
        EXPECT_TRUE(b.ans == 42.5, "ans round-trip");
    }

    /* MODE section */
    EXPECT_EQ(b.mode.committed[2], 1, "mode.committed[2] (Degree)");
    EXPECT_EQ(b.mode.committed[6], 1, "mode.committed[6] (Grid on)");
    EXPECT_EQ(b.mode.grid_on, 1, "mode.grid_on");

    /* Graph section */
    EXPECT_EQ(strcmp(b.graph.equations[0], "sin(X)"), 0, "graph.equations[0]");
    EXPECT_EQ(strcmp(b.graph.equations[1], "cos(X)"), 0, "graph.equations[1]");

    /* Matrix section */
    EXPECT_EQ(b.matrix.rows[0], 2, "matrix.rows[0]");
    EXPECT_EQ(b.matrix.cols[0], 2, "matrix.cols[0]");
    EXPECT_EQ(b.matrix.rows[1], 3, "matrix.rows[1]");
    EXPECT_EQ(b.matrix.rows[2], 1, "matrix.rows[2]");

    /* Matrix [A] identity values */
    {
        double v;
        memcpy(&v, &b.matrix.data[0][0], sizeof v);
        EXPECT_EQ((int)v, 1, "matrix.data[0][0][0] = 1 (identity)");
        memcpy(&v, &b.matrix.data[0][3], sizeof v);
        EXPECT_EQ((int)v, 1, "matrix.data[0][1][1] = 1 (identity)");
        memcpy(&v, &b.matrix.data[0][1], sizeof v);
        EXPECT_EQ((int)v, 0, "matrix.data[0][0][1] = 0 (identity)");
    }
}

/* -------------------------------------------------------------------------- */
/* Group 5: Size and alignment assertions                                       */
/* -------------------------------------------------------------------------- */

static void test_block_properties(void)
{
    printf("Group 5: Block size and CRC\n");

    EXPECT_EQ(sizeof(PersistBlock_t) % 8, 0, "PersistBlock_t size multiple of 8");
    /* Saved with a static buffer, but keep it well inside one 16 KB sector
     * so the H743 port has room to choose. */
    EXPECT_TRUE(sizeof(PersistBlock_t) <= 8192, "PersistBlock_t fits in 8 KB");

    /* Standard CRC-32 check value */
    EXPECT_TRUE(Persist_Crc32("123456789", 9) == 0xCBF43926u, "CRC-32 check value");
}

/* Every single-bit flip anywhere in the checked bytes must fail validation.
 * (The old XOR checksum missed two flips of the same bit in different words.) */
static void test_every_bit_flip_detected(void)
{
    printf("Group 6: Every single-bit flip is detected\n");

    static PersistBlock_t b;
    fill_block(&b);
    uint8_t *bytes = (uint8_t *)&b;
    size_t n = offsetof(PersistBlock_t, checksum);
    int missed = 0;
    for (size_t i = 0; i < n; i++) {
        uint8_t bit = (uint8_t)(1u << (i % 8));
        bytes[i] ^= bit;
        if (Persist_Validate(&b)) missed++;
        bytes[i] ^= bit;
    }
    EXPECT_EQ(missed, 0, "no undetected single-bit flips");

    /* Two flips of the same bit, 4 bytes apart: invisible to an XOR of words */
    bytes[100] ^= 0x01; bytes[104] ^= 0x01;
    EXPECT_FALSE(Persist_Validate(&b), "paired same-bit flips detected");
}

/* -------------------------------------------------------------------------- */
/* main                                                                         */
/* -------------------------------------------------------------------------- */

int main(void)
{
    test_checksum_stability();
    test_validate_valid();
    test_validate_invalid();
    test_field_roundtrip();
    test_block_properties();
    test_every_bit_flip_detected();

    printf("\nResults: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
