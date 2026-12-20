/* lcd_logic.h — FMC timing values, the ILI9341 init sequence, ID and bus
 * checks, and the landscape rotation (pure, host-tested). Used by the
 * calculator's display driver (App/HW/Display/lcd.c) and by bringup/. */
#ifndef LCD_LOGIC_H
#define LCD_LOGIC_H

#include <stdint.h>
#include <stdbool.h>

/* FMC bank 1, mode A, at fmc_ker_ck = 80 MHz (PLL1Q)
 * [IC_GUIDE §8 Firmware rules 1–2, Timing table]. */
#define LCD_FMC_KER_HZ 80000000u
#define LCD_WR_ADDSET  2u
#define LCD_WR_DATAST  3u
#define LCD_RD_ADDSET  8u
#define LCD_RD_DATAST  29u
#define LCD_BUSTURN    0u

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

/* ── Init sequence ────────────────────────────────────────────────────────
 * Sent after the hardware reset and before Sleep Out. Power, VCOM and gamma
 * from EastRising's 8080-16bit demo for the ER-TFT028A2-4, with IC_GUIDE §8's
 * changes: F6h = 01 00 00 (system interface, internal clock), no B0h,
 * COLMOD 55h, TEON mode 1 [IC_GUIDE §8 Gotchas "The Discovery's init
 * sequence...", Firmware rule 5]. */
#define LCD_INIT_MAX_PARAMS 15
typedef struct {
    uint8_t cmd;
    uint8_t n;                             /* parameter bytes, 0 to 15 */
    uint8_t p[LCD_INIT_MAX_PARAMS];
} lcd_init_cmd_t;

extern const lcd_init_cmd_t lcd_init_seq[];
extern const unsigned       lcd_init_seq_len;

/* Parameters of cmd in lcd_init_seq, or NULL if it isn't sent. */
const lcd_init_cmd_t *lcd_init_find(uint8_t cmd);

/* ── Landscape rotation ────────────────────────────────────────────────────
 * The panel is 240 × 320 portrait and always scans its 320 rows in native
 * order; the calculator draws 320 × 240 landscape into a whole frame.
 * Rotating in software and writing the changed part in native row order
 * from TE keeps the write ahead of the scan, so no refresh tears; MADCTL
 * rotation would write across the scan (TECHNICAL "Display") [IC_GUIDE §8
 * Gotchas "Write in the panel's scan order", Firmware rule 7].
 *   LCD_ROT_CCW  logical (x, y) -> native (y, 319 - x)   (the prototype's)
 *   LCD_ROT_CW   logical (x, y) -> native (239 - y, x)
 * LCD_ROTATION (below) is the one the case needs. */
#define LCD_NATIVE_W  240u
#define LCD_NATIVE_H  320u
#define LCD_LOGICAL_W 320u
#define LCD_LOGICAL_H 240u

typedef enum { LCD_ROT_CCW,
               LCD_ROT_CW } lcd_rot_t;

/* The way round the panel sits in the case. First light (2026-12-19, rev 1
 * board, carrier rev A): with LCD_ROT_CCW the picture came out 180° off, so
 * it is LCD_ROT_CW: logical top-left is native (239, 0). */
#define LCD_ROTATION LCD_ROT_CW

typedef struct {
    uint16_t x0, y0, x1, y1;               /* inclusive corners */
} lcd_rect_t;

/* The native window (CASET x0..x1, PASET y0..y1) a logical rectangle covers. */
lcd_rect_t lcd_native_rect(lcd_rect_t logical, lcd_rot_t rot);

/* The logical rectangle a native window shows (lcd_native_rect's inverse). */
lcd_rect_t lcd_logical_rect(lcd_rect_t native, lcd_rot_t rot);

/* Copy a logical rectangle's pixels to dst in the order the panel's RAMWR
 * wants for lcd_native_rect(). src is the rectangle's top-left pixel, its
 * rows src_stride pixels apart (the width for a packed strip, LCD_LOGICAL_W
 * in the whole frame). dst advances by dst_step per pixel: 0 for the FMC
 * data register, 1 to fill an array. */
void lcd_rotate_copy(const uint16_t *src, unsigned src_stride, lcd_rect_t logical, lcd_rot_t rot,
                     volatile uint16_t *dst, int dst_step);

/* Cut a native window into windows of whole native rows, top to bottom,
 * each at most max_px pixels (one row if a row is longer), and call each()
 * on them in turn: the order the panel scans. */
void lcd_native_chunks(lcd_rect_t native, uint32_t max_px, void (*each)(lcd_rect_t window, void *ctx),
                       void *ctx);

/* ── Test pattern (the console's "lcd pattern") ────────────────────────────
 * A logical 320 × 240 picture, drawn through the whole path (the frame, TE,
 * native-row chunks, rotation, the two MDMA buffers, the D-cache clean).
 * Each part shows a different fault:
 *   - corners: a 24 × 24 square in each, red top-left, green top-right,
 *     blue bottom-left, yellow bottom-right. Squares in the wrong corners =
 *     rotation or mirror; red and blue swapped and cyan for yellow = BGR.
 *   - a 1-pixel white frame on the outermost pixels: a window off by one.
 *   - bands: each 10-row band is one of three greys in turn and holds a
 *     10 × 10 white step 11 pixels right of the band above's. A lost,
 *     repeated or stale chunk (13 native rows: a slice 13 pixels wide; a
 *     buffer sent before the cache was cleaned) breaks the staircase. */
#define LCD_PATTERN_STRIP 10u /* the bands' height */
uint16_t lcd_pattern_px(unsigned x, unsigned y);

#endif
