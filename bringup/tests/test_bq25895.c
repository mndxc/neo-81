/* BQ25895 register decode [TI SLUSC88C §8.4] and the I²C1 timing [IC_GUIDE §2]. */
#include "test.h"
#include "bq25895_regs.h"
#include "i2c_timing.h"

int main(void)
{
    /* Power-up defaults [IC_GUIDE §2 Limits "Defaults at power-up"] */
    EXPECT_EQ(bq_iinlim_ma(0x08), 500, "REG00 default 0001000 = 500 mA");
    EXPECT_EQ(bq_iinlim_ma(0x3F), 3250, "IINLIM max 3.25 A");
    EXPECT_EQ(bq_ichg_ma(0x20), 2048, "REG04 default 2.048 A");
    EXPECT_EQ(bq_watchdog_s(0x9D), 40, "REG07 default watchdog 40 s");
    EXPECT_EQ(bq_watchdog_s(0x8D), 0, "WATCHDOG 00 = off");

    /* The start-up rules [IC_GUIDE §2 Firmware rules 1-3] */
    uint8_t r04 = bq_r04_ichg(0x20, BQ_ICHG_BRINGUP_CODE);
    EXPECT_EQ(bq_ichg_ma(r04), 512, "bring-up ICHG = 512 mA (start at 500)");
    EXPECT_EQ(bq_r04_ichg(0xA0, 8) & 0x80, 0x80, "EN_PUMPX kept");
    EXPECT_EQ(bq_r07_watchdog_off(0x9D), 0x8D, "watchdog bits cleared, rest kept");
    uint8_t r02 = bq_r02_detection_off(0x3D);  /* REG02 default 00111101 */
    EXPECT_EQ(r02 & (BQ_R02_AUTO_DPDM_EN | BQ_R02_HVDCP_EN | BQ_R02_MAXC_EN | BQ_R02_ICO_EN), 0,
              "AUTO_DPDM, HVDCP, MAXC, ICO all cleared");
    EXPECT_EQ(r02 & 0x20, 0x20, "BOOST_FREQ kept");
    EXPECT_EQ(bq_r02_detection_off(0xBD) & BQ_R02_CONV_START, 0, "never writes CONV_START back as 1");
    EXPECT_EQ(bq_r03_charge(0x3A, false) & BQ_R03_CHG_CONFIG, 0, "charge off clears CHG_CONFIG");
    EXPECT_EQ(bq_r03_charge(0x2A, true) & BQ_R03_CHG_CONFIG, BQ_R03_CHG_CONFIG, "charge on sets it");
    EXPECT_EQ(bq_r03_charge(0x7A, false) & BQ_R03_WD_RST, 0, "never writes WD_RST back");
    EXPECT_EQ(bq_r03_charge(0x3A, false) & BQ_R03_OTG_CONFIG, BQ_R03_OTG_CONFIG, "OTG_CONFIG untouched");

    /* Status and ADC */
    EXPECT_STREQ(bq_vbus_stat(0xA0), "Unknown adapter (500 mA)", "VBUS_STAT 101");
    EXPECT_STREQ(bq_vbus_stat(0x20), "USB host SDP", "VBUS_STAT 001");
    EXPECT_STREQ(bq_chrg_stat(0x10), "Fast charging", "CHRG_STAT 10");
    EXPECT_STREQ(bq_chrg_fault(0x20), "thermal shutdown", "CHRG_FAULT 10");
    EXPECT_STREQ(bq_ntc_fault(0x02), "TS hot", "NTC 010");
    EXPECT_EQ(bq_batv_mv(0x00), 2304, "BATV offset");
    EXPECT_EQ(bq_batv_mv(0x5E), 2304 + 94 * 20, "BATV 0x5E");
    EXPECT_EQ(bq_vbusv_mv(0x80 | 24), 5000, "VBUSV 24 steps = 5.0 V, VBUS_GD bit ignored");
    EXPECT_EQ(bq_ichgr_ma(10), 500, "ICHGR 50 mA steps");
    EXPECT_EQ(bq_tspct_x1000(0), 21000, "TS offset 21 %");
    EXPECT_TRUE(bq_is_bq25895(0x39), "PN 111 = BQ25895");
    EXPECT_FALSE(bq_is_bq25895(0x01), "PN 000 is not");

    char line[160];
    bq_describe(0x0B, 0xA4, line, sizeof line);
    EXPECT_TRUE(strstr(line, "Unknown adapter") && strstr(line, "PG=1"), "REG0B description");
    bq_describe(0x14, 0x39, line, sizeof line);
    EXPECT_TRUE(strstr(line, "BQ25895") != NULL, "REG14 description");

    /* I²C1 at ≤ 100 kHz, standard-mode minimums (tLOW 4.7 µs, tHIGH 4.0 µs, tSU;DAT 250 ns) */
    i2c_timing_t t = i2c_timing_decode(I2C1_TIMINGR, I2C1_KERNEL_HZ);
    EXPECT_TRUE(t.t_low_ns >= 4700, "tLOW >= 4.7 us");
    EXPECT_TRUE(t.t_high_ns >= 4000, "tHIGH >= 4.0 us");
    EXPECT_TRUE(t.f_scl_max_hz <= 100000, "SCL <= 100 kHz even before rise/sync delays");
    EXPECT_TRUE(t.t_scldel_ns >= 250 + 300, "setup covers tSU;DAT + the ~0.3 us rise");
    EXPECT_EQ(t.t_sdadel_ns, 200, "SDADEL 200 ns");
    TEST_DONE();
}
