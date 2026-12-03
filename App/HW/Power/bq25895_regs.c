/* bq25895_regs.c — BQ25895 register decode (TI SLUSC88C §8.4). Pure. */
#include <stdio.h>
#include "bq25895_regs.h"

uint32_t bq_iinlim_ma(uint8_t r00) { return 100u + (r00 & BQ_R00_IINLIM_MASK) * 50u; }  /* REG00 */
uint32_t bq_ichg_ma(uint8_t r04) { return (r04 & BQ_R04_ICHG_MASK) * 64u; }           /* REG04 */

uint32_t bq_watchdog_s(uint8_t r07)                                                       /* REG07[5:4] */
{
    static const uint8_t s[4] = {0, 40, 80, 160};
    return s[(r07 & BQ_R07_WATCHDOG_MASK) >> 4];
}

const char *bq_vbus_stat(uint8_t r0b)                                                     /* REG0B[7:5] */
{
    static const char *const t[8] = {
        "No input",
        "USB host SDP",
        "USB CDP (1.5 A)",
        "USB DCP (3.25 A)",
        "HV DCP / MaxCharge (1.5 A)",
        "Unknown adapter (500 mA)",
        "Non-standard adapter",
        "OTG",
    };
    return t[r0b >> 5];
}

const char *bq_chrg_stat(uint8_t r0b)                                                     /* REG0B[4:3] */
{
    static const char *const t[4] = {"Not charging", "Pre-charge", "Fast charging", "Charge done"};
    return t[(r0b >> 3) & 3u];
}

const char *bq_chrg_fault(uint8_t r0c)                                                    /* REG0C[5:4] */
{
    static const char *const t[4] = {"normal", "input fault", "thermal shutdown", "safety timer expired"};
    return t[(r0c >> 4) & 3u];
}

const char *bq_ntc_fault(uint8_t r0c)                                                     /* REG0C[2:0] */
{
    switch (r0c & 7u) {
    case 0: return "normal";
    case 1: return "TS cold";
    case 2: return "TS hot";
    case 5: return "TS cold (boost)";
    case 6: return "TS hot (boost)";
    default: return "reserved";
    }
}

uint32_t bq_batv_mv(uint8_t r0e) { return 2304u + (r0e & 0x7Fu) * 20u; }                /* REG0E */
uint32_t bq_sysv_mv(uint8_t r0f) { return 2304u + (r0f & 0x7Fu) * 20u; }                /* REG0F */
uint32_t bq_tspct_x1000(uint8_t r10) { return 21000u + (r10 & 0x7Fu) * 465u; }           /* REG10 */
uint32_t bq_vbusv_mv(uint8_t r11) { return 2600u + (r11 & 0x7Fu) * 100u; }               /* REG11 */
uint32_t bq_ichgr_ma(uint8_t r12) { return (r12 & 0x7Fu) * 50u; }                        /* REG12 */
bool     bq_is_bq25895(uint8_t r14) { return (r14 & BQ_R14_PN_MASK) == BQ_R14_PN_BQ25895; } /* REG14[5:3] */

uint8_t bq_r02_detection_off(uint8_t r02)
{
    /* Clear AUTO_DPDM_EN, HVDCP_EN, MAXC_EN, ICO_EN (REG02 bits 0, 3, 2, 4)
     * [IC_GUIDE §2 Firmware rule 3]. Never write CONV_START back as 1. */
    return (uint8_t)(r02 & ~(BQ_R02_AUTO_DPDM_EN | BQ_R02_HVDCP_EN | BQ_R02_MAXC_EN |
                             BQ_R02_ICO_EN | BQ_R02_CONV_START));
}

uint8_t bq_r04_ichg(uint8_t r04, uint8_t code)
{
    return (uint8_t)((r04 & BQ_R04_EN_PUMPX) | (code & BQ_R04_ICHG_MASK));
}

uint8_t bq_r07_watchdog_off(uint8_t r07)
{
    /* WATCHDOG = 00 [IC_GUIDE §2 Firmware rule 2]. */
    return (uint8_t)(r07 & ~BQ_R07_WATCHDOG_MASK);
}

uint8_t bq_r03_charge(uint8_t r03, bool enable)
{
    /* CHG_CONFIG; never write WD_RST back as 1. */
    uint8_t v = (uint8_t)(r03 & ~(BQ_R03_CHG_CONFIG | BQ_R03_WD_RST));
    return enable ? (uint8_t)(v | BQ_R03_CHG_CONFIG) : v;
}

size_t bq_describe(uint8_t reg, uint8_t v, char *out, size_t n)
{
    int k;
    switch (reg) {
    case 0x00:
        k = snprintf(out, n, "EN_HIZ=%u EN_ILIM=%u IINLIM=%lu mA", (v >> 7) & 1u, (v >> 6) & 1u,
                     (unsigned long)bq_iinlim_ma(v));
        break;
    case 0x02:
        k = snprintf(out, n, "CONV_START=%u CONV_RATE=%u BOOST_FREQ=%u ICO_EN=%u HVDCP_EN=%u MAXC_EN=%u AUTO_DPDM_EN=%u",
                     (v >> 7) & 1u, (v >> 6) & 1u, (v >> 5) & 1u, (v >> 4) & 1u, (v >> 3) & 1u,
                     (v >> 2) & 1u, v & 1u);
        break;
    case 0x03:
        k = snprintf(out, n, "OTG_CONFIG=%u CHG_CONFIG=%u SYS_MIN=%u mV", (v >> 5) & 1u, (v >> 4) & 1u,
                     3000u + ((v >> 1) & 7u) * 100u);
        break;
    case 0x04: k = snprintf(out, n, "ICHG=%lu mA", (unsigned long)bq_ichg_ma(v)); break;
    case 0x06: k = snprintf(out, n, "VREG=%u mV", 3840u + (v >> 2) * 16u); break;
    case 0x07:
        k = snprintf(out, n, "EN_TERM=%u WATCHDOG=%lu s%s EN_TIMER=%u", (v >> 7) & 1u,
                     (unsigned long)bq_watchdog_s(v), bq_watchdog_s(v) ? "" : " (off)", (v >> 3) & 1u);
        break;
    case 0x09:
        k = snprintf(out, n, "BATFET_DIS=%u BATFET_DLY=%u BATFET_RST_EN=%u", (v >> 5) & 1u, (v >> 3) & 1u,
                     (v >> 2) & 1u);
        break;
    case 0x0B:
        k = snprintf(out, n, "VBUS_STAT=%s, %s, PG=%u, VSYS_STAT=%u", bq_vbus_stat(v), bq_chrg_stat(v),
                     (v >> 2) & 1u, v & 1u);
        break;
    case 0x0C:
        k = snprintf(out, n, "WATCHDOG_FAULT=%u BOOST_FAULT=%u CHRG_FAULT=%s BAT_FAULT=%u NTC=%s",
                     (v >> 7) & 1u, (v >> 6) & 1u, bq_chrg_fault(v), (v >> 3) & 1u, bq_ntc_fault(v));
        break;
    case 0x0E: k = snprintf(out, n, "THERM_STAT=%u BATV=%lu mV", (v >> 7) & 1u, (unsigned long)bq_batv_mv(v)); break;
    case 0x0F: k = snprintf(out, n, "SYSV=%lu mV", (unsigned long)bq_sysv_mv(v)); break;
    case 0x10: {
        uint32_t t = bq_tspct_x1000(v);
        k          = snprintf(out, n, "TS=%lu.%02lu %% of REGN (expect ~59.5)", (unsigned long)(t / 1000u),
                              (unsigned long)((t % 1000u) / 10u));
    } break;
    case 0x11: k = snprintf(out, n, "VBUS_GD=%u VBUSV=%lu mV", (v >> 7) & 1u, (unsigned long)bq_vbusv_mv(v)); break;
    case 0x12: k = snprintf(out, n, "ICHGR=%lu mA", (unsigned long)bq_ichgr_ma(v)); break;
    case 0x13:
        k = snprintf(out, n, "VDPM_STAT=%u IDPM_STAT=%u IDPM_LIM=%lu mA", (v >> 7) & 1u, (v >> 6) & 1u,
                     (unsigned long)(100u + (v & 0x3Fu) * 50u));
        break;
    case 0x14:
        k = snprintf(out, n, "PN=%u%u%u (%s) DEV_REV=%u", (v >> 5) & 1u, (v >> 4) & 1u, (v >> 3) & 1u,
                     bq_is_bq25895(v) ? "BQ25895" : "NOT a BQ25895", v & 3u);
        break;
    default: k = snprintf(out, n, "-"); break;
    }
    return k < 0 ? 0 : (size_t)k;
}
