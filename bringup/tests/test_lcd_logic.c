/* FMC register values and the ILI9341 timing they produce [IC_GUIDE §8 Timing, Firmware rules 1-2]. */
#include "test.h"
#include "lcd_logic.h"

int main(void)
{
    uint32_t bcr = lcd_fmc_bcr1();
    EXPECT_EQ(bcr >> 31, 1, "FMCEN set (global FMC enable on the H7)");
    EXPECT_EQ((bcr >> 14) & 1, 1, "EXTMOD: separate write timing");
    EXPECT_EQ((bcr >> 12) & 1, 1, "WREN");
    EXPECT_EQ((bcr >> 4) & 3, 1, "MWID 01 = 16 bit");
    EXPECT_EQ((bcr >> 2) & 3, 0, "MTYP 00 = SRAM");
    EXPECT_EQ((bcr >> 1) & 1, 0, "MUXEN off");
    EXPECT_EQ((bcr >> 6) & 1, 0, "FACCEN off");
    EXPECT_EQ((bcr >> 13) & 1, 0, "WAITEN off");
    EXPECT_EQ((bcr >> 21) & 1, 0, "write FIFO on (WFDIS 0)");
    EXPECT_EQ((bcr >> 7) & 1, 1, "reserved bit 7 kept at its reset value");
    EXPECT_EQ(bcr & 1, 1, "MBKEN");

    uint32_t btr = lcd_fmc_btr1(), bwtr = lcd_fmc_bwtr1();
    EXPECT_EQ(btr & 0xF, 8, "read ADDSET 8");
    EXPECT_EQ((btr >> 8) & 0xFF, 29, "read DATAST 29");
    EXPECT_EQ((btr >> 28) & 3, 0, "read ACCMOD A");
    EXPECT_EQ(bwtr & 0xF, 2, "write ADDSET 2");
    EXPECT_EQ((bwtr >> 8) & 0xFF, 3, "write DATAST 3");
    EXPECT_EQ((bwtr >> 28) & 3, 0, "write ACCMOD A");
    EXPECT_EQ((bwtr >> 20) & 0xFF, 0xFF, "BWTR reserved bits 27:20 at reset value");

    lcd_bus_timing_t t = lcd_bus_timing(btr, bwtr, LCD_FMC_KER_HZ);
    EXPECT_EQ(t.write_cycle_ns, 75, "write cycle 75 ns (>= 66)");
    EXPECT_EQ(t.wrx_low_ns, 37, "WRX low 37.5 ns (>= 15)");
    EXPECT_EQ(t.data_hold_ps, 13000, "data hold 13 ns (>= 10)");
    EXPECT_EQ(t.read_cycle_ns, 475, "read cycle 475 ns (>= 450)");
    EXPECT_EQ(t.rdx_low_ns, 362, "RDX low 362.5 ns (>= 355)");
    EXPECT_TRUE(lcd_bus_timing_ok(&t), "inside every ILI9341 limit at 80 MHz");

    /* Why the kernel clock comes off HCLK3: at 200 MHz the hold is 5.5 ns */
    lcd_bus_timing_t fast = lcd_bus_timing(btr, bwtr, 200000000u);
    EXPECT_FALSE(lcd_bus_timing_ok(&fast), "same values at HCLK3 200 MHz fail (hold, cycle)");
    lcd_bus_timing_t mhz100 = lcd_bus_timing(btr, bwtr, 100000000u);
    EXPECT_EQ(mhz100.data_hold_ps, 10500, "100 MHz: 10.5 ns hold, the stated ceiling");

    uint16_t good[4] = { 0x00AA, 0x0000, 0x0093, 0x0041 };
    uint16_t bad[4] = { 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF };
    uint16_t hi[4] = { 0x1200, 0xFF00, 0x7793, 0x0041 };
    EXPECT_TRUE(lcd_id_ok(good), "ID 00 93 41");
    EXPECT_FALSE(lcd_id_ok(bad), "floating bus fails");
    EXPECT_TRUE(lcd_id_ok(hi), "only D[7:0] count for the ID");

    uint16_t sig[17][3];
    for (int k = 0; k < 17; k++) { sig[k][0] = (uint16_t)k; sig[k][1] = 0; sig[k][2] = 0; }
    EXPECT_EQ(lcd_signature_clashes(sig, 17), 0, "all distinct: no clash");
    sig[5][0] = sig[9][0];
    EXPECT_EQ(lcd_signature_clashes(sig, 17), (1u << 5) | (1u << 9), "two alike: both flagged");
    TEST_DONE();
}
