/**
 * @file    test_charger.c
 * @brief   The charger's pure logic: BQ25895 register decode and the
 *          start-up rules [IC_GUIDE §2 Firmware 1–3], the I²C1 timing, the
 *          CC advertisement and the input it allows with the USB link
 *          [§10], and when saving is
 *          allowed [§5 rule 7].
 */

#include <string.h>
#include "unity.h"
#include "bq25895_regs.h"
#include "charger_logic.h"
#include "i2c_timing.h"

void setUp(void) {}
void tearDown(void) {}

static void test_power_up_defaults_decode(void)
{
    TEST_ASSERT_EQUAL_UINT32(500, bq_iinlim_ma(0x08));
    TEST_ASSERT_EQUAL_UINT32(3250, bq_iinlim_ma(0x3F));
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(2048, bq_ichg_ma(0x20), "the unsafe default the rules replace");
    TEST_ASSERT_EQUAL_UINT32(40, bq_watchdog_s(0x9D));
    TEST_ASSERT_EQUAL_UINT32(0, bq_watchdog_s(0x8D));
}

static void test_start_up_register_values(void)
{
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(512, bq_ichg_ma(bq_r04_ichg(0x20, BQ_ICHG_BRINGUP_CODE)), "start at 500 mA");
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x80, bq_r04_ichg(0xA0, 8) & 0x80, "EN_PUMPX kept");
    TEST_ASSERT_EQUAL_HEX8(0x8D, bq_r07_watchdog_off(0x9D));
    uint8_t r02 = bq_r02_detection_off(0x3D);
    TEST_ASSERT_EQUAL_HEX8(0, r02 & (BQ_R02_AUTO_DPDM_EN | BQ_R02_HVDCP_EN | BQ_R02_MAXC_EN | BQ_R02_ICO_EN));
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x20, r02 & 0x20, "BOOST_FREQ kept");
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0, bq_r02_detection_off(0xBD) & BQ_R02_CONV_START, "CONV_START not written back");
    TEST_ASSERT_EQUAL_HEX8(0, bq_r03_charge(0x3A, false) & BQ_R03_CHG_CONFIG);
    TEST_ASSERT_EQUAL_HEX8(BQ_R03_CHG_CONFIG, bq_r03_charge(0x2A, true) & BQ_R03_CHG_CONFIG);
    TEST_ASSERT_EQUAL_HEX8(0, bq_r03_charge(0x7A, false) & BQ_R03_WD_RST);
}

static void test_status_and_adc_decode(void)
{
    TEST_ASSERT_EQUAL_STRING("USB host SDP", bq_vbus_stat(0x20));
    TEST_ASSERT_EQUAL_STRING("Fast charging", bq_chrg_stat(0x10));
    TEST_ASSERT_EQUAL_STRING("thermal shutdown", bq_chrg_fault(0x20));
    TEST_ASSERT_EQUAL_STRING("TS hot", bq_ntc_fault(0x02));
    TEST_ASSERT_EQUAL_UINT32(2304 + 94 * 20, bq_batv_mv(0x5E));
    TEST_ASSERT_EQUAL_UINT32(5000, bq_vbusv_mv(0x80 | 24));
    TEST_ASSERT_TRUE(bq_is_bq25895(0x39));
    TEST_ASSERT_FALSE(bq_is_bq25895(0x01));
    char line[160];
    bq_describe(0x0B, 0xA4, line, sizeof line);
    TEST_ASSERT_NOT_NULL(strstr(line, "Unknown adapter"));
}

/* The console's register dump, field by field. Expected values are worked
 * from the datasheet (SLUSC88C §9.5), not from the decoder's own formulas. */
static void test_describe_matches_the_datasheet(void)
{
    static const struct {
        uint8_t     reg, v;
        const char *want;
    } cases[] = {
        {0x06, 0x5E, "VREG=4208 mV"},                     /* 3.840 V + 23 × 16 mV: the power-up 4.208 V */
        {0x10, 0x52, "TS=59.13 %"},                       /* 21 % + 82 × 0.465 % */
        {0x0C, 0x08, "BAT_FAULT=1"},                      /* REG0C bit 3 */
        {0x0C, 0x10, "BAT_FAULT=0"},                      /* bit 4 is CHRG_FAULT's */
        {0x14, 0x39, "PN=111 (BQ25895) DEV_REV=1"},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        char line[160];
        bq_describe(cases[i].reg, cases[i].v, line, sizeof line);
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(line, cases[i].want), cases[i].want);
    }
}

static void test_i2c_timing_is_standard_mode_with_margin(void)
{
    i2c_timing_t t = i2c_timing_decode(I2C1_TIMINGR, I2C1_KERNEL_HZ);
    TEST_ASSERT_TRUE(t.t_low_ns >= 4700);
    TEST_ASSERT_TRUE(t.t_high_ns >= 4000);
    TEST_ASSERT_TRUE(t.f_scl_max_hz <= 100000);
    TEST_ASSERT_TRUE_MESSAGE(t.t_scldel_ns >= 250 + 300, "setup covers tSU;DAT + the ≈ 0.3 µs rise");
    /* Each field decoded exactly (RM0433 I2C_TIMINGR): PRESC 1 at 100 MHz gives
     * tPRESC = 20 ns; tSCLDEL = (SCLDEL + 1) x tPRESC, tSDADEL = SDADEL x tPRESC,
     * tSCLH = (SCLH + 1) x tPRESC, tSCLL = (SCLL + 1) x tPRESC. */
    i2c_timing_t f = i2c_timing_decode((1u << 28) | (4u << 20) | (2u << 16) | (9u << 8) | 19u, 100000000u);
    TEST_ASSERT_EQUAL_UINT32(100, f.t_scldel_ns);
    TEST_ASSERT_EQUAL_UINT32(40, f.t_sdadel_ns);
    TEST_ASSERT_EQUAL_UINT32(200, f.t_high_ns);
    TEST_ASSERT_EQUAL_UINT32(400, f.t_low_ns);
    /* Why CubeMX's own value is replaced at start-up. */
    i2c_timing_t cube = i2c_timing_decode(0x10C0ECFFu, I2C1_KERNEL_HZ);
    TEST_ASSERT_TRUE_MESSAGE(cube.t_scldel_ns < 250 + 300, "CubeMX's 0x10C0ECFF lacks the setup margin");
}

static void test_cc_thresholds(void)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(CC_NONE, cc_decode(0, 0), "nothing attached");
    TEST_ASSERT_EQUAL_INT(CC_NONE, cc_decode(275, 10));
    TEST_ASSERT_EQUAL_INT(CC_DEFAULT, cc_decode(10, 420));
    TEST_ASSERT_EQUAL_INT_MESSAGE(CC_DEFAULT, cc_decode(659, 0), "just under 0.66 V");
    TEST_ASSERT_EQUAL_INT(CC_1A5, cc_decode(0, 660));
    TEST_ASSERT_EQUAL_INT(CC_1A5, cc_decode(920, 0));
    TEST_ASSERT_EQUAL_INT(CC_3A0, cc_decode(0, 1230));
    TEST_ASSERT_EQUAL_INT_MESSAGE(CC_3A0, cc_decode(1310, 15), "either orientation");
}

static void test_cc_bands_survive_the_vdda_tolerance(void)
{
    /* The spec's decision bands for Rd ± 10 % [IC_GUIDE §10]: a voltage in
     * the band, read against the worst-case VDDA as if it were nominal,
     * still lands on the right side of each threshold. */
    struct {
        uint32_t mv;
        cc_adv_t want;
    } cases[] = {
        {450, CC_DEFAULT},
        {550, CC_DEFAULT},
        {800, CC_1A5},
        {1100, CC_1A5},
        {1400, CC_3A0},
        {2000, CC_3A0},
    };
    uint32_t vdda[] = {3007, 3298};
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; i++)
        for (unsigned v = 0; v < 2; v++) {
            uint32_t raw = (uint32_t)((uint64_t)cases[i].mv * 65535u / vdda[v]);
            TEST_ASSERT_EQUAL_INT(cases[i].want, cc_decode(adc16_to_mv(raw, CHARGER_VDDA_MV), 0));
        }
}

static void test_input_limit_policy_and_register(void)
{
    TEST_ASSERT_EQUAL_UINT32(1500, charger_input(CC_1A5, USB_BUS_UNCONFIGURED, false).iinlim_ma);
    TEST_ASSERT_EQUAL_UINT32(3000, charger_input(CC_3A0, USB_BUS_UNCONFIGURED, false).iinlim_ma);
    TEST_ASSERT_EQUAL_UINT32(100, bq_iinlim_ma(bq_r00_iinlim(0x08, 100)));
    TEST_ASSERT_EQUAL_UINT32(1500, bq_iinlim_ma(bq_r00_iinlim(0x08, 1500)));
    TEST_ASSERT_EQUAL_UINT32(3000, bq_iinlim_ma(bq_r00_iinlim(0x08, 3000)));
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(3250, bq_iinlim_ma(bq_r00_iinlim(0, 9000)), "clamped");
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0xC0, bq_r00_iinlim(0xC8, 1500) & 0xC0, "EN_HIZ and EN_ILIM kept");
}

/* Every advertisement × link state × cell, against IC_GUIDE §10 Firmware. */
static void test_input_follows_the_usb_link(void)
{
    static const struct {
        cc_adv_t    adv;
        usb_bus_t   bus;
        bool        cell;
        uint32_t    ma;
        bool        hiz;
        const char *why;
    } cases[] = {
        {CC_DEFAULT, USB_BUS_UNCONFIGURED, true, 100, false, "computer port, not configured: 100 mA"},
        {CC_DEFAULT, USB_BUS_CONFIGURED, true, 500, false, "configured: the 500 mA bMaxPower"},
        {CC_DEFAULT, USB_BUS_SUSPENDED, true, 100, true, "suspended with a cell: input off"},
        {CC_DEFAULT, USB_BUS_SUSPENDED, false, 100, false, "suspended, no cell: never cut the only power"},
        {CC_DEFAULT, USB_BUS_CONFIGURED, false, 500, false, "no cell doesn't change the configured limit"},
        {CC_NONE, USB_BUS_UNCONFIGURED, true, 100, false, "VBUS with no CC: like Default"},
        {CC_NONE, USB_BUS_CONFIGURED, true, 500, false, "no CC but enumerated"},
        {CC_NONE, USB_BUS_SUSPENDED, true, 100, false, "CC gone in suspend (unplugged): input back on"},
        {CC_1A5, USB_BUS_SUSPENDED, true, 1500, false, "1.5 A: also in suspend"},
        {CC_1A5, USB_BUS_CONFIGURED, true, 1500, false, "1.5 A: enumeration doesn't lower it"},
        {CC_3A0, USB_BUS_SUSPENDED, true, 3000, false, "3 A: also in suspend"},
    };
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        charger_input_t in = charger_input(cases[i].adv, cases[i].bus, cases[i].cell);
        TEST_ASSERT_EQUAL_UINT32_MESSAGE(cases[i].ma, in.iinlim_ma, cases[i].why);
        TEST_ASSERT_EQUAL_MESSAGE(cases[i].hiz, in.hiz, cases[i].why);
    }
}

static void test_cell_seen_only_off_usb(void)
{
    TEST_ASSERT_FALSE_MESSAGE(charger_cell_seen(false, false, false), "no reading yet");
    TEST_ASSERT_FALSE_MESSAGE(charger_cell_seen(false, true, true), "on USB: can't tell");
    TEST_ASSERT_TRUE_MESSAGE(charger_cell_seen(false, true, false), "running without VBUS: a cell");
    TEST_ASSERT_TRUE_MESSAGE(charger_cell_seen(true, true, true), "kept once seen");
}

static void test_save_allowed(void)
{
    TEST_ASSERT_TRUE_MESSAGE(charger_save_allowed(false, false, 0), "no reading yet: allowed");
    TEST_ASSERT_TRUE(charger_save_allowed(false, true, 3600));
    TEST_ASSERT_FALSE_MESSAGE(charger_save_allowed(false, true, 3580), "on battery below the warning");
    TEST_ASSERT_TRUE_MESSAGE(charger_save_allowed(true, true, 3000), "USB in: always");
}

static void test_low_battery_warning(void)
{
    TEST_ASSERT_FALSE_MESSAGE(charger_battery_low(false, false, false, 0), "no reading yet");
    TEST_ASSERT_FALSE(charger_battery_low(false, false, true, 3600));
    TEST_ASSERT_TRUE_MESSAGE(charger_battery_low(false, false, true, 3580), "on where saving stops");
    TEST_ASSERT_FALSE(charger_save_allowed(false, true, 3580));
    TEST_ASSERT_TRUE_MESSAGE(charger_battery_low(true, false, true, 3680), "a lighter load isn't a charge");
    TEST_ASSERT_FALSE(charger_battery_low(true, false, true, 3700));
    TEST_ASSERT_FALSE_MESSAGE(charger_battery_low(true, true, true, 3500), "charging");
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_power_up_defaults_decode);
    RUN_TEST(test_start_up_register_values);
    RUN_TEST(test_status_and_adc_decode);
    RUN_TEST(test_describe_matches_the_datasheet);
    RUN_TEST(test_i2c_timing_is_standard_mode_with_margin);
    RUN_TEST(test_cc_thresholds);
    RUN_TEST(test_cc_bands_survive_the_vdda_tolerance);
    RUN_TEST(test_input_limit_policy_and_register);
    RUN_TEST(test_input_follows_the_usb_link);
    RUN_TEST(test_cell_seen_only_off_usb);
    RUN_TEST(test_save_allowed);
    RUN_TEST(test_low_battery_warning);
    return UNITY_END();
}
