/* lcd_logic.c — see lcd_logic.h. Pure. */
#include "lcd_logic.h"
#include <stddef.h>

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
    return (0u << 28) | (0xFu << 24) | (0xFu << 20) | (LCD_BUSTURN << 16) | (LCD_RD_DATAST << 8) | (1u << 4) | LCD_RD_ADDSET;
}

uint32_t lcd_fmc_bwtr1(void)
{
    /* Bits 27:20 reserved, kept at their reset value (0xFF). */
    return (0u << 28) | (0xFFu << 20) | (LCD_BUSTURN << 16) | (LCD_WR_DATAST << 8) | (1u << 4) | LCD_WR_ADDSET;
}

lcd_bus_timing_t lcd_bus_timing(uint32_t btr, uint32_t bwtr, uint32_t ker_hz)
{
    uint32_t         t_ps     = (uint32_t)(1000000000000ull / ker_hz);
    uint32_t         w_addset = bwtr & 0xFu, w_datast = (bwtr >> 8) & 0xFFu;
    uint32_t         r_addset = btr & 0xFu, r_datast = (btr >> 8) & 0xFFu;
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

const lcd_init_cmd_t lcd_init_seq[] = {
    {0xCF, 3, {0x00, 0xC3, 0x30}},                       /* power control B */
    {0xED, 4, {0x64, 0x03, 0x12, 0x81}},                 /* power-on sequence */
    {0xE8, 3, {0x85, 0x10, 0x79}},                       /* driver timing A */
    {0xCB, 5, {0x39, 0x2C, 0x00, 0x34, 0x02}},           /* power control A */
    {0xF7, 1, {0x20}},                                   /* pump ratio */
    {0xEA, 2, {0x00, 0x00}},                             /* driver timing B */
    {0xC0, 1, {0x22}},                                   /* power control 1 */
    {0xC1, 1, {0x11}},                                   /* power control 2 */
    {0xC5, 2, {0x3A, 0x1C}},                             /* VCOM 1 */
    {0xC7, 1, {0xA9}},                                   /* VCOM 2 */
    {0x36, 1, {0x08}},                                   /* MADCTL: BGR, native portrait */
    {0x3A, 1, {0x55}},                                   /* COLMOD: 16 bit/px */
    {0xB1, 2, {0x00, 0x1B}},                             /* frame rate: 70 Hz */
    {0xB6, 2, {0x0A, 0xA2}},                             /* display function control */
    {0xF6, 3, {0x01, 0x00, 0x00}},                       /* interface: system, internal clock */
    {0xF2, 1, {0x00}},                                   /* 3-gamma off */
    {0x26, 1, {0x01}},                                   /* gamma curve 1 */
    {0xE0, 15, {0x0F, 0x3F, 0x2F, 0x0C, 0x10, 0x0A, 0x53, 0xD5, 0x40, 0x0A, 0x13, 0x03, 0x08, 0x03, 0x00}}, /* positive gamma */
    {0xE1, 15, {0x00, 0x00, 0x10, 0x03, 0x0F, 0x05, 0x2C, 0xA2, 0x3F, 0x05, 0x0E, 0x0C, 0x37, 0x3C, 0x0F}}, /* negative gamma */
    {0x21, 0, {0}},                                      /* INVON: the vendor demo's, for this IPS panel */
    {0x35, 1, {0x00}},                                   /* TEON, mode 1: V-blank only */
};
const unsigned lcd_init_seq_len = sizeof lcd_init_seq / sizeof lcd_init_seq[0];

const lcd_init_cmd_t *lcd_init_find(uint8_t cmd)
{
    for (unsigned i = 0; i < lcd_init_seq_len; i++)
        if (lcd_init_seq[i].cmd == cmd) return &lcd_init_seq[i];
    return NULL;
}

lcd_rect_t lcd_native_rect(lcd_rect_t l, lcd_rot_t rot)
{
    lcd_rect_t n;
    if (rot == LCD_ROT_CCW) {
        n.x0 = l.y0;
        n.x1 = l.y1;
        n.y0 = (uint16_t)(LCD_NATIVE_H - 1u - l.x1);
        n.y1 = (uint16_t)(LCD_NATIVE_H - 1u - l.x0);
    } else {
        n.x0 = (uint16_t)(LCD_NATIVE_W - 1u - l.y1);
        n.x1 = (uint16_t)(LCD_NATIVE_W - 1u - l.y0);
        n.y0 = l.x0;
        n.y1 = l.x1;
    }
    return n;
}

lcd_rect_t lcd_logical_rect(lcd_rect_t n, lcd_rot_t rot)
{
    lcd_rect_t l;
    if (rot == LCD_ROT_CCW) {
        l.x0 = (uint16_t)(LCD_NATIVE_H - 1u - n.y1);
        l.x1 = (uint16_t)(LCD_NATIVE_H - 1u - n.y0);
        l.y0 = n.x0;
        l.y1 = n.x1;
    } else {
        l.x0 = n.y0;
        l.x1 = n.y1;
        l.y0 = (uint16_t)(LCD_NATIVE_W - 1u - n.x1);
        l.y1 = (uint16_t)(LCD_NATIVE_W - 1u - n.x0);
    }
    return l;
}

void lcd_rotate_copy(const uint16_t *src, unsigned stride, lcd_rect_t l, lcd_rot_t rot,
                     volatile uint16_t *dst, int dst_step)
{
    /* Native rows outer, native columns inner (the panel's RAMWR order). */
    if (rot == LCD_ROT_CCW) {
        /* native row 319 - x rises as x falls; native column = y */
        for (int x = l.x1; x >= l.x0; x--)
            for (int y = l.y0; y <= l.y1; y++) {
                *dst = src[(unsigned)(y - l.y0) * stride + (unsigned)(x - l.x0)];
                dst += dst_step;
            }
    } else {
        /* native row = x; native column 239 - y rises as y falls */
        for (int x = l.x0; x <= l.x1; x++)
            for (int y = l.y1; y >= l.y0; y--) {
                *dst = src[(unsigned)(y - l.y0) * stride + (unsigned)(x - l.x0)];
                dst += dst_step;
            }
    }
}

void lcd_native_chunks(lcd_rect_t n, uint32_t max_px, void (*each)(lcd_rect_t window, void *ctx), void *ctx)
{
    uint32_t rows = max_px / (uint32_t)(n.x1 - n.x0 + 1u);
    if (rows == 0) rows = 1;
    for (uint32_t y = n.y0; y <= n.y1; y += rows) {
        uint32_t   last = y + rows - 1u < n.y1 ? y + rows - 1u : n.y1;
        lcd_rect_t w    = {n.x0, (uint16_t)y, n.x1, (uint16_t)last};
        each(w, ctx);
    }
}

uint16_t lcd_pattern_px(unsigned x, unsigned y)
{
    static const uint16_t greys[3] = {0x18C3, 0x3186, 0x4A49};
    const unsigned        c        = 24u; /* corner square */
    if (x == 0 || y == 0 || x == LCD_LOGICAL_W - 1u || y == LCD_LOGICAL_H - 1u) return 0xFFFF;
    bool left = x < c, right = x >= LCD_LOGICAL_W - c;
    bool top = y < c, bottom = y >= LCD_LOGICAL_H - c;
    if (top && left) return 0xF800;     /* red */
    if (top && right) return 0x07E0;    /* green */
    if (bottom && left) return 0x001F;  /* blue */
    if (bottom && right) return 0xFFE0; /* yellow */
    unsigned s    = y / LCD_PATTERN_STRIP;
    unsigned step = 30u + 11u * s;
    if (x >= step && x < step + 10u) return 0xFFFF;
    return greys[s % 3u];
}
