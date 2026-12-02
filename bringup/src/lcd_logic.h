/* lcd_logic.h — FMC timing values and ILI9341 checks (pure, host-tested). */
#ifndef LCD_LOGIC_H
#define LCD_LOGIC_H

#include <stdint.h>
#include <stdbool.h>

/* FMC bank 1, mode A, at fmc_ker_ck = 80 MHz (PLL1Q)
 * [IC_GUIDE §8 Firmware rules 1–2, Timing table]. */
#define LCD_FMC_KER_HZ   80000000u
#define LCD_WR_ADDSET    2u
#define LCD_WR_DATAST    3u
#define LCD_RD_ADDSET    8u
#define LCD_RD_DATAST    29u
#define LCD_BUSTURN      0u

/* FMC_BCR1: SRAM (MTYP 00), 16-bit (MWID 01), WREN, EXTMOD, write FIFO on
 * (WFDIS 0), no wait, no burst, FMCEN (bit 31, the global FMC enable on the
 * H7), bit 7 kept at its reset value 1 [IC_GUIDE §8 Firmware rule 2;
 * RM0433 FMC_BCRx]. */
uint32_t lcd_fmc_bcr1(void);
uint32_t lcd_fmc_btr1(void);     /* read timing (and the reserved/sync bits at reset) */
uint32_t lcd_fmc_bwtr1(void);    /* write timing */

typedef struct {
    uint32_t write_cycle_ns, wrx_low_ns, wrx_high_ns, data_hold_ps;
    uint32_t read_cycle_ns, rdx_low_ns, rdx_high_ns;
} lcd_bus_timing_t;

/* What the FMC produces for given BTR/BWTR at a kernel clock (RM0433 Fig
 * 101/102, mode A; data hold = one kernel clock + 0.5 ns, DS12110 T165). */
lcd_bus_timing_t lcd_bus_timing(uint32_t btr, uint32_t bwtr, uint32_t ker_hz);

/* ILI9341 limits [IC_GUIDE §8 Timing]: t_WC ≥ 66, WRL/WRH ≥ 15, hold ≥ 10,
 * GRAM read cycle ≥ 450, RDX low ≥ 355, RDX high ≥ 90 ns. */
bool lcd_bus_timing_ok(const lcd_bus_timing_t *t);

/* RDID4 (D3h): dummy, then 00h 93h 41h on D[7:0] [IC_GUIDE §8 Firmware rule 5]. */
bool lcd_id_ok(const uint16_t words[4]);

/* Data-line test: n read-back signatures (one per written pattern, 3 words
 * each). Returns a bit mask of patterns whose signature equals another's
 * (bit k set = pattern k is not distinguishable). 0 = every line works. */
uint32_t lcd_signature_clashes(const uint16_t sig[][3], int n);

#endif
