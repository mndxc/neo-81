/* rev_policy.h — silicon-revision rules and CRS settings (pure logic, host-tested). */
#ifndef REV_POLICY_H
#define REV_POLICY_H

#include <stdint.h>
#include <stdbool.h>

/* DBGMCU_IDC REV_ID values (named apart from the HAL's REV_ID_Y / REV_ID_V). */
#define SILICON_REV_Y 0x1003u
#define SILICON_REV_V 0x2003u

enum crs_sync { CRS_SYNC_USB_SOF,
                CRS_SYNC_LSE };

typedef struct {
    const char   *name;      /* "Y", "V", "X", "Z" or "unknown" */
    uint8_t       lsedrv;        /* RCC_BDCR LSEDRV[1:0] value to write */
    enum crs_sync crs;     /* what the CRS trims HSI48 against */
    uint32_t      sysclk_hz;    /* CPU clock to run at */
} rev_policy_t;

rev_policy_t rev_policy(uint16_t rev_id);

/* CRS_CFGR value for a given sync source: SYNCSRC, SYNCDIV, FELIM, RELOAD. */
uint32_t crs_cfgr_value(enum crs_sync sync);
/* The parts, for the report and the tests. */
void crs_params(enum crs_sync sync, uint32_t *reload, uint32_t *felim,
                uint32_t *syncdiv_code, uint32_t *syncsrc_code);

/* Bootloader version byte at 0x1FF1E7FE: 0x90/0x91/0x92 → text. */
const char *bootloader_note(uint8_t v);

#endif
