/* Silicon-revision rules [IC_GUIDE §1 Firmware rule 1, Gotchas "Errata"] and CRS values [RM0433 §9.4.6]. */
#include "test.h"
#include "rev_policy.h"

int main(void)
{
    rev_policy_t y = rev_policy(0x1003);
    EXPECT_STREQ(y.name, "Y", "0x1003 is rev Y");
    EXPECT_EQ(y.lsedrv, 1, "rev Y: LSEDRV 01 = Medium-high (ES0392 2.2.15)");
    EXPECT_EQ(y.crs, CRS_SYNC_LSE, "rev Y: CRS on LSE (ES0392 2.2.3)");
    EXPECT_EQ(y.sysclk_hz, 400000000u, "rev Y: 400 MHz");

    rev_policy_t v = rev_policy(0x2003);
    EXPECT_STREQ(v.name, "V", "0x2003 is rev V");
    EXPECT_EQ(v.lsedrv, 2, "rev V: LSEDRV 10 = Medium-high");
    EXPECT_EQ(v.crs, CRS_SYNC_USB_SOF, "rev V: CRS on SOF");
    EXPECT_EQ(v.sysclk_hz, 400000000u, "400 MHz until rev V is confirmed");

    rev_policy_t x = rev_policy(0x2001);
    EXPECT_EQ(x.lsedrv, 2, "other revisions: LSEDRV 10");
    rev_policy_t u = rev_policy(0);
    EXPECT_EQ(u.lsedrv, 3, "unreadable REV_ID: High drive works on every revision");
    EXPECT_EQ(u.crs, CRS_SYNC_LSE, "unreadable REV_ID: CRS on LSE works everywhere");

    uint32_t reload, felim, div, src;
    crs_params(CRS_SYNC_USB_SOF, &reload, &felim, &div, &src);
    EXPECT_EQ(reload, 47999, "SOF RELOAD = 48 MHz / 1 kHz - 1 (reset value)");
    EXPECT_EQ(felim, 34, "SOF FELIM = 34 (reset value)");
    EXPECT_EQ(src, 2, "SYNCSRC 10 = USB SOF");
    crs_params(CRS_SYNC_LSE, &reload, &felim, &div, &src);
    EXPECT_EQ(div, 5, "LSE: SYNCDIV 101 = /32");
    EXPECT_EQ(reload, 46874, "LSE: RELOAD = 48 MHz / 1024 Hz - 1");
    EXPECT_EQ(felim, 33, "LSE: FELIM = ceil(46875 x 0.14 % / 2)");
    EXPECT_TRUE(reload > 128u * felim, "RELOAD > 128 x FELIM (RM0433 caution)");
    EXPECT_EQ(crs_cfgr_value(CRS_SYNC_USB_SOF), 0x2022BB7Fu, "CFGR for SOF matches RM0433 reset fields + SYNCSRC");

    EXPECT_TRUE(strstr(bootloader_note(0x90), "NRST") != NULL, "V9.0 note mentions the NRST pulse");
    EXPECT_TRUE(strstr(bootloader_note(0x91), "bank 2") != NULL, "V9.1 note mentions bank 2");
    TEST_DONE();
}
