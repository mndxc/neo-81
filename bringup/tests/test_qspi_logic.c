/* W25Q128 ID/status decode and the QUADSPI clock [IC_GUIDE §5]. */
#include "test.h"
#include "qspi_logic.h"

int main(void)
{
    uint8_t iq[3] = { 0xEF, 0x40, 0x18 }, im[3] = { 0xEF, 0x70, 0x18 };
    uint8_t ff[3] = { 0xFF, 0xFF, 0xFF }, zz[3] = { 0, 0, 0 }, other[3] = { 0xC2, 0x20, 0x18 };
    EXPECT_EQ(w25_check_jedec(iq), W25_ID_OK, "EF 40 18 = -IQ");
    EXPECT_EQ(w25_check_jedec(im), W25_ID_IM_PART, "EF 70 18 = -IM (wrong part)");
    EXPECT_EQ(w25_check_jedec(ff), W25_ID_NO_ANSWER, "all FF");
    EXPECT_EQ(w25_check_jedec(zz), W25_ID_NO_ANSWER, "all 00");
    EXPECT_EQ(w25_check_jedec(other), W25_ID_WRONG, "another vendor");
    EXPECT_EQ(w25_drv_percent(0x60), 25, "DRV 11 = 25 % (-IQ default)");
    EXPECT_EQ(w25_drv_percent(0x00), 100, "DRV 00 = 100 %");

    EXPECT_EQ(qspi_clock_hz(200000000u), 50000000u, "200 MHz / 4 = 50 MHz [IC_GUIDE §5 rule 1]");
    EXPECT_TRUE(qspi_clock_hz(200000000u) <= 63000000u, "under the ~63 MHz SSHIFT-off read limit");
    EXPECT_EQ(QSPI_FSIZE, 23, "FSIZE 23 = 16 MB");
    EXPECT_TRUE((QSPI_CSHT + 1u) * 20u >= 50u, "CS high >= 50 ns at 50 MHz");

    uint8_t a[64], b[64];
    test_pattern(a, sizeof a, 1);
    test_pattern(b, sizeof b, 1);
    EXPECT_EQ(count_mismatches(a, b, sizeof a), 0, "pattern is repeatable");
    test_pattern(b, sizeof b, 2);
    EXPECT_TRUE(count_mismatches(a, b, sizeof a) > 50, "different seed, different pattern");

    memcpy(b, a, sizeof a);
    b[3] ^= 0x40;                 /* high nibble bit 2 -> IO2 */
    b[9] ^= 0x01;                 /* low nibble bit 0 -> IO0 */
    EXPECT_EQ(quad_io_error_mask(a, b, sizeof a), 0x05, "errors traced to IO0 and IO2");
    EXPECT_EQ(count_mismatches(a, b, sizeof a), 2, "two bytes wrong");
    TEST_DONE();
}
