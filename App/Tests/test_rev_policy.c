/**
 * @file    test_rev_policy.c
 * @brief   Silicon-revision rules [IC_GUIDE §1 Firmware rule 1, Gotchas
 *          "Errata"] and CRS register values [RM0433 §9.4.6].
 */

#include <string.h>
#include "unity.h"
#include "rev_policy.h"

void setUp(void) {}
void tearDown(void) {}

static void test_rev_y_swaps_lsedrv_and_syncs_crs_to_lse(void)
{
    rev_policy_t y = rev_policy(SILICON_REV_Y);
    TEST_ASSERT_EQUAL_STRING("Y", y.name);
    TEST_ASSERT_EQUAL_MESSAGE(1, y.lsedrv, "rev Y: LSEDRV 01 = Medium-high (ES0392 2.2.15)");
    TEST_ASSERT_EQUAL_MESSAGE(CRS_SYNC_LSE, y.crs, "rev Y: CRS on the LSE (ES0392 2.2.3)");
    TEST_ASSERT_EQUAL_UINT32(400000000u, y.sysclk_hz);
}

static void test_rev_v_uses_documented_lsedrv_and_sof(void)
{
    rev_policy_t v = rev_policy(SILICON_REV_V);
    TEST_ASSERT_EQUAL_STRING("V", v.name);
    TEST_ASSERT_EQUAL_MESSAGE(2, v.lsedrv, "rev V: LSEDRV 10 = Medium-high");
    TEST_ASSERT_EQUAL(CRS_SYNC_USB_SOF, v.crs);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(400000000u, v.sysclk_hz, "400 MHz until rev V is confirmed");
    TEST_ASSERT_EQUAL_MESSAGE(2, rev_policy(0x2001u).lsedrv, "other revisions: LSEDRV 10");
}

static void test_unreadable_rev_id_picks_settings_safe_on_every_revision(void)
{
    rev_policy_t u = rev_policy(0);
    TEST_ASSERT_EQUAL_MESSAGE(3, u.lsedrv, "High drive is High on every revision");
    TEST_ASSERT_EQUAL(CRS_SYNC_LSE, u.crs);
}

static void test_crs_values(void)
{
    uint32_t reload, felim, div, src;
    crs_params(CRS_SYNC_USB_SOF, &reload, &felim, &div, &src);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(47999u, reload, "SOF: 48 MHz / 1 kHz - 1 (reset value)");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(34u, felim, "SOF: FELIM reset value");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(3u, src,
                                     "SYNCSRC 11 = USB2 (OTG_FS, PA11/PA12) SOF; 10 is OTG_HS, never synced on the board");

    crs_params(CRS_SYNC_LSE, &reload, &felim, &div, &src);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(5u, div, "LSE: SYNCDIV 101 = /32");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(46874u, reload, "LSE: 48 MHz / 1024 Hz - 1");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(33u, felim, "LSE: ceil(46875 x 0.14 % / 2)");
    TEST_ASSERT_TRUE_MESSAGE(reload > 128u * felim, "RELOAD > 128 x FELIM (RM0433 caution)");
    TEST_ASSERT_EQUAL_HEX32(0x3022BB7Fu, crs_cfgr_value(CRS_SYNC_USB_SOF));
    /* SYNCSRC 01 [29:28], SYNCDIV 101 [26:24], FELIM 33 [23:16], RELOAD 46874 [15:0] (RM0433 CRS_CFGR) */
    TEST_ASSERT_EQUAL_HEX32(0x1521B71Au, crs_cfgr_value(CRS_SYNC_LSE));
}

static void test_bootloader_notes(void)
{
    TEST_ASSERT_NOT_NULL(strstr(bootloader_note(0x90), "NRST"));
    TEST_ASSERT_NOT_NULL(strstr(bootloader_note(0x91), "bank 2"));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_rev_y_swaps_lsedrv_and_syncs_crs_to_lse);
    RUN_TEST(test_rev_v_uses_documented_lsedrv_and_sof);
    RUN_TEST(test_unreadable_rev_id_picks_settings_safe_on_every_revision);
    RUN_TEST(test_crs_values);
    RUN_TEST(test_bootloader_notes);
    return UNITY_END();
}
