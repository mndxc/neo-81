/* lcd_logic.c — see lcd_logic.h. Pure. */
#include "lcd_logic.h"

uint32_t lcd_fmc_bcr1(void)
{
    return (1u << 31)      /* FMCEN */
         | (1u << 14)      /* EXTMOD: separate write timing (BWTR1) */
         | (1u << 12)      /* WREN */
         | (1u << 7)       /* reserved, reset value 1 */
         | (1u << 4)       /* MWID = 01: 16 bit */
         | (0u << 2)       /* MTYP = 00: SRAM */
         | (1u << 0);      /* MBKEN */
}

uint32_t lcd_fmc_btr1(void)
{
    /* ACCMOD 00 = mode A; CLKDIV/DATLAT left at their reset values (unused
     * in asynchronous mode); ADDHLD 1 (unused in mode A, kept non-zero). */
    return (0u << 28) | (0xFu << 24) | (0xFu << 20) | (LCD_BUSTURN << 16)
         | (LCD_RD_DATAST << 8) | (1u << 4) | LCD_RD_ADDSET;
}

uint32_t lcd_fmc_bwtr1(void)
{
    /* Bits 27:20 reserved, kept at their reset value (0xFF). */
    return (0u << 28) | (0xFFu << 20) | (LCD_BUSTURN << 16)
         | (LCD_WR_DATAST << 8) | (1u << 4) | LCD_WR_ADDSET;
}

lcd_bus_timing_t lcd_bus_timing(uint32_t btr, uint32_t bwtr, uint32_t ker_hz)
{
    uint32_t t_ps = (uint32_t)(1000000000000ull / ker_hz);
    uint32_t w_addset = bwtr & 0xFu, w_datast = (bwtr >> 8) & 0xFFu;
    uint32_t r_addset = btr & 0xFu,  r_datast = (btr >> 8) & 0xFFu;
    lcd_bus_timing_t t;
    t.write_cycle_ns = (w_addset + w_datast + 1u) * t_ps / 1000u;
    t.wrx_low_ns     = w_datast * t_ps / 1000u;
    t.wrx_high_ns    = (1u + w_addset) * t_ps / 1000u;   /* back-to-back writes */
    t.data_hold_ps   = t_ps + 500u;
    t.read_cycle_ns  = (r_addset + r_datast + 1u) * t_ps / 1000u;
    t.rdx_low_ns     = r_datast * t_ps / 1000u;
    t.rdx_high_ns    = (1u + r_addset) * t_ps / 1000u;
    return t;
}

bool lcd_bus_timing_ok(const lcd_bus_timing_t *t)
{
    return t->write_cycle_ns >= 66u && t->wrx_low_ns >= 15u && t->wrx_high_ns >= 15u &&
           t->data_hold_ps >= 10000u && t->read_cycle_ns >= 450u && t->rdx_low_ns >= 355u &&
           t->rdx_high_ns >= 90u;
}

bool lcd_id_ok(const uint16_t words[4])
{
    return (words[1] & 0xFFu) == 0x00u && (words[2] & 0xFFu) == 0x93u && (words[3] & 0xFFu) == 0x41u;
}

uint32_t lcd_signature_clashes(const uint16_t sig[][3], int n)
{
    uint32_t bad = 0;
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            if (sig[i][0] == sig[j][0] && sig[i][1] == sig[j][1] && sig[i][2] == sig[j][2])
                bad |= (1u << i) | (1u << j);
    return bad;
}
