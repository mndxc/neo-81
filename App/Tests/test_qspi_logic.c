/**
 * @file    test_qspi_logic.c
 * @brief   W25Q128 ID and status decode, the QUADSPI clock, and the
 *          bring-up test-pattern checks [IC_GUIDE §5].
 */

#include <string.h>
#include "unity.h"
#include "qspi_logic.h"

void setUp(void) {}
void tearDown(void) {}

static void test_jedec_ids(void)
{
    uint8_t iq[3] = {0xEF, 0x40, 0x18}, im[3] = {0xEF, 0x70, 0x18};
    uint8_t ff[3] = {0xFF, 0xFF, 0xFF}, zz[3] = {0, 0, 0}, other[3] = {0xC2, 0x20, 0x18};
    TEST_ASSERT_EQUAL_INT(W25_ID_OK, w25_check_jedec(iq));
    TEST_ASSERT_EQUAL_INT_MESSAGE(W25_ID_IM_PART, w25_check_jedec(im), "-IM: QE = 0, the wrong part");
    TEST_ASSERT_EQUAL_INT(W25_ID_NO_ANSWER, w25_check_jedec(ff));
    TEST_ASSERT_EQUAL_INT(W25_ID_NO_ANSWER, w25_check_jedec(zz));
    TEST_ASSERT_EQUAL_INT(W25_ID_WRONG, w25_check_jedec(other));
}

static void test_drive_strength(void)
{
    TEST_ASSERT_EQUAL_UINT_MESSAGE(25, w25_drv_percent(0x60), "DRV 11 = 25 %, the -IQ default");
    TEST_ASSERT_EQUAL_UINT(100, w25_drv_percent(0x00));
}

static void test_clock_and_register_values(void)
{
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(50000000u, qspi_clock_hz(200000000u), "200 MHz / 4 [rule 1]");
    TEST_ASSERT_TRUE_MESSAGE(qspi_clock_hz(200000000u) <= 63000000u, "under the SSHIFT-off read limit");
    TEST_ASSERT_EQUAL_UINT(23, QSPI_FSIZE);
    TEST_ASSERT_TRUE_MESSAGE((QSPI_CSHT + 1u) * 20u >= 50u, "CS high >= 50 ns at 50 MHz");
}

static void test_patterns_and_io_line_errors(void)
{
    uint8_t a[64], b[64];
    test_pattern(a, sizeof a, 1);
    test_pattern(b, sizeof b, 1);
    TEST_ASSERT_EQUAL_size_t(0, count_mismatches(a, b, sizeof a));
    test_pattern(b, sizeof b, 2);
    TEST_ASSERT_TRUE(count_mismatches(a, b, sizeof a) > 50);
    memcpy(b, a, sizeof a);
    b[3] ^= 0x40; /* high nibble bit 2: IO2 */
    b[9] ^= 0x01; /* low nibble bit 0: IO0 */
    TEST_ASSERT_EQUAL_HEX8(0x05, quad_io_error_mask(a, b, sizeof a));
    TEST_ASSERT_EQUAL_size_t(2, count_mismatches(a, b, sizeof a));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_jedec_ids);
    RUN_TEST(test_drive_strength);
    RUN_TEST(test_clock_and_register_values);
    RUN_TEST(test_patterns_and_io_line_errors);
    return UNITY_END();
}
