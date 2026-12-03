/* bq25895_regs.h — BQ25895 register map and decode (pure, host-tested).
 * Used by App/HW/Power/charger.c and by bringup/.
 * Register and bit positions from TI SLUSC88C §8.4 (REG00–REG14). */
#ifndef BQ25895_REGS_H
#define BQ25895_REGS_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define BQ_NREGS 0x15   /* REG00..REG14 */

/* REG00 */
#define BQ_R00_EN_HIZ         0x80u
#define BQ_R00_IINLIM_MASK    0x3Fu
/* REG02 */
#define BQ_R02_CONV_START     0x80u
#define BQ_R02_CONV_RATE      0x40u
#define BQ_R02_ICO_EN         0x10u
#define BQ_R02_HVDCP_EN       0x08u
#define BQ_R02_MAXC_EN        0x04u
#define BQ_R02_FORCE_DPDM     0x02u
#define BQ_R02_AUTO_DPDM_EN   0x01u
/* REG03 */
#define BQ_R03_WD_RST         0x40u
#define BQ_R03_OTG_CONFIG     0x20u
#define BQ_R03_CHG_CONFIG     0x10u
/* REG04 */
#define BQ_R04_EN_PUMPX       0x80u
#define BQ_R04_ICHG_MASK      0x7Fu
/* REG07 */
#define BQ_R07_WATCHDOG_MASK  0x30u
/* REG09 */
#define BQ_R09_BATFET_DIS     0x20u
#define BQ_R09_BATFET_DLY     0x08u
#define BQ_R09_BATFET_RST_EN  0x04u
/* REG0C */
#define BQ_R0C_WATCHDOG_FAULT 0x80u
/* REG11 */
#define BQ_R11_VBUS_GD        0x80u
/* REG14 */
#define BQ_R14_PN_MASK        0x38u
#define BQ_R14_PN_BQ25895     0x38u   /* PN[2:0] = 111 */

/* Bring-up charger settings [IC_GUIDE §2 Firmware rules 1–3]. */
#define BQ_ICHG_BRINGUP_CODE 8u      /* 8 × 64 mA = 512 mA: "start at 500 mA" */

uint32_t    bq_iinlim_ma(uint8_t r00);
uint32_t    bq_ichg_ma(uint8_t r04);
uint32_t    bq_watchdog_s(uint8_t r07);           /* 0 = disabled */
const char *bq_vbus_stat(uint8_t r0b);
const char *bq_chrg_stat(uint8_t r0b);
const char *bq_chrg_fault(uint8_t r0c);
const char *bq_ntc_fault(uint8_t r0c);
uint32_t    bq_batv_mv(uint8_t r0e);
uint32_t    bq_sysv_mv(uint8_t r0f);
uint32_t    bq_tspct_x1000(uint8_t r10);          /* TS as % of REGN × 1000 */
uint32_t    bq_vbusv_mv(uint8_t r11);
uint32_t    bq_ichgr_ma(uint8_t r12);
bool        bq_is_bq25895(uint8_t r14);

/* The register values bring-up writes (read-modify-write of the current value). */
uint8_t bq_r02_detection_off(uint8_t r02);     /* clear AUTO_DPDM, HVDCP, MAXC, ICO */
uint8_t bq_r04_ichg(uint8_t r04, uint8_t code);
uint8_t bq_r07_watchdog_off(uint8_t r07);
uint8_t bq_r03_charge(uint8_t r03, bool enable);

/* One line per register: "REG0B 0x34  VBUS_STAT=Unknown adapter ..." */
size_t bq_describe(uint8_t reg, uint8_t val, char *out, size_t n);

#endif
