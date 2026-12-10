/* rev_policy.c — what the silicon revision changes, from IC_GUIDE §1.
 * Pure logic: no register access, so it builds and runs in the host tests. */
#include "rev_policy.h"

rev_policy_t rev_policy(uint16_t rev_id)
{
    rev_policy_t p;
    /* Run at 400 MHz on every revision until rev V is confirmed on the board
     * [IC_GUIDE §1 Firmware rule 1, Limits "480 MHz (VOS0)"; ES0392 2.2.21]. */
    p.sysclk_hz = 400000000u;

    switch (rev_id) {
    case SILICON_REV_Y:
        /* Rev Y: LSEDRV bits are swapped, 01 = Medium-high (ES0392 2.2.15),
         * and the CRS can't sync to USB SOF, so sync it to the LSE (ES0392
         * 2.2.3) [IC_GUIDE §1 Gotchas "Errata", Firmware rule 1]. */
        p.name   = "Y";
        p.lsedrv = 1u;
        p.crs    = CRS_SYNC_LSE;
        break;
    case 0x0000u:
        /* REV_ID unreadable: LSEDRV = 11 (High) is High on every revision
         * (the erratum only swaps 01/10), and CRS-on-LSE works on every
         * revision. Bring-up's own choice, not an IC_GUIDE rule: reported. */
        p.name   = "unknown";
        p.lsedrv = 3u;
        p.crs    = CRS_SYNC_LSE;
        break;
    default:
        /* Every other revision: LSEDRV = 10 for Medium-high
         * [IC_GUIDE §1 Gotchas "2.2.15": "10 on everything else"]. */
        p.name   = (rev_id == SILICON_REV_V) ? "V" : (rev_id == 0x2001u) ? "X"
                                                 : (rev_id == 0x1001u)   ? "Z"
                                                                         : "other";
        p.lsedrv = 2u;
        p.crs    = CRS_SYNC_USB_SOF;
        break;
    }
    return p;
}

/* RM0433 §9.4.6: RELOAD = fTARGET / fSYNC − 1, FELIM = fTARGET / fSYNC ×
 * STEP / 2, rounded up, STEP = 0.14 %. RELOAD must exceed 128 × FELIM.
 * LSE: divide by 32 (SYNCDIV = 101) so fSYNC = 1024 Hz and one count is
 * ≈ 21 ppm, the same resolution as the 1 kHz SOF. */
void crs_params(enum crs_sync sync, uint32_t *reload, uint32_t *felim,
                uint32_t *syncdiv_code, uint32_t *syncsrc_code)
{
    uint32_t ratio_x1000;   /* fTARGET / fSYNC × 1000 */
    if (sync == CRS_SYNC_LSE) {
        *syncsrc_code = 1u;               /* 01: LSE */
        *syncdiv_code = 5u;               /* 101: ÷32 */
        ratio_x1000   = (uint32_t)((48000000ull * 1000u * 32u) / 32768u); /* 46 875 000 */
    } else {
        /* 11: USB2 = OTG_FS, our PA11/PA12 core. 10 is OTG_HS (USB1), which
         * never runs here: the CRS then never syncs. RM0433 Table 87 says 00
         * for USB2 SOF; that is wrong. On the board 00 never synced either and
         * 11 synced at once, as the HAL's RCC_CRS_SYNC_SOURCE_USB2 says
         * (measured 2026-12-09, GOTCHAS #24). */
        *syncsrc_code = 3u;
        *syncdiv_code = 0u;
        ratio_x1000   = 48000u * 1000u;
    }
    *reload = ratio_x1000 / 1000u - 1u;
    /* ratio × 0.14 % / 2 = ratio × 7 / 10000, rounded up */
    uint64_t num = (uint64_t)ratio_x1000 * 7u;
    uint64_t den = 10000ull * 1000u;
    *felim       = (uint32_t)((num + den - 1u) / den);
}

uint32_t crs_cfgr_value(enum crs_sync sync)
{
    uint32_t reload, felim, div, src;
    crs_params(sync, &reload, &felim, &div, &src);
    return (src << 28) | (div << 24) | (felim << 16) | reload;
}

const char *bootloader_note(uint8_t v)
{
    /* AN2606 Table 146 via IC_GUIDE §1 Gotchas "USB DFU" and FIRST_FLASH. */
    switch (v) {
    case 0x90: return "V9.0: needs an extra NRST pulse after power-on; locks PWR_CR3 until power-off";
    case 0x91: return "V9.1: bank 2 erase returns early (bank 1 images are fine)";
    case 0x92: return "V9.2: no known trap on this board";
    default: return "not a known H74x bootloader version";
    }
}
