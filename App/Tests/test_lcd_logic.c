/**
 * @file    test_lcd_logic.c
 * @brief   The display's pure logic: FMC register values and the bus timing
 *          they give [IC_GUIDE §8 Timing, Firmware rules 1–2], the init
 *          sequence's 8080-mode rules [§8 Gotchas, rule 5], the ID and
 *          data-line checks, the landscape rotation [§8 rule 7], and the
 *          console's test pattern.
 */

#include <string.h>
#include "unity.h"
#include "lcd_logic.h"

void setUp(void) {}
void tearDown(void) {}

/* ── FMC registers and timing ───────────────────────────────────────────── */

static void test_bcr1_fields(void)
{
    uint32_t bcr = lcd_fmc_bcr1();
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1u, bcr >> 31, "FMCEN: the H7's global FMC enable");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1u, (bcr >> 14) & 1u, "EXTMOD: separate write timing");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1u, (bcr >> 12) & 1u, "WREN");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1u, (bcr >> 4) & 3u, "MWID 01 = 16 bit");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0u, (bcr >> 2) & 3u, "MTYP 00 = SRAM");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0u, (bcr >> 1) & 1u, "MUXEN off");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0u, (bcr >> 6) & 1u, "FACCEN off");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0u, (bcr >> 13) & 1u, "WAITEN off");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0u, (bcr >> 21) & 1u, "write FIFO on (WFDIS 0)");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1u, (bcr >> 7) & 1u, "reserved bit 7 at its reset value");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(1u, bcr & 1u, "MBKEN");
}

static void test_timing_registers(void)
{
    uint32_t btr = lcd_fmc_btr1(), bwtr = lcd_fmc_bwtr1();
    TEST_ASSERT_EQUAL_UINT32(8u, btr & 0xFu);
    TEST_ASSERT_EQUAL_UINT32(29u, (btr >> 8) & 0xFFu);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0u, (btr >> 28) & 3u, "read ACCMOD A");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0xFFu, (btr >> 20) & 0xFFu, "BTR CLKDIV and DATLAT at reset values");
    TEST_ASSERT_EQUAL_UINT32(2u, bwtr & 0xFu);
    TEST_ASSERT_EQUAL_UINT32(3u, (bwtr >> 8) & 0xFFu);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0u, (bwtr >> 28) & 3u, "write ACCMOD A");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(0xFFu, (bwtr >> 20) & 0xFFu, "BWTR reserved bits at reset value");
}

static void test_bus_timing_inside_panel_limits_at_80_mhz(void)
{
    lcd_bus_timing_t t = lcd_bus_timing(lcd_fmc_btr1(), lcd_fmc_bwtr1(), LCD_FMC_KER_HZ);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(75u, t.write_cycle_ns, "write cycle 75 ns (>= 66)");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(37u, t.wrx_low_ns, "WRX low 37.5 ns (>= 15)");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(13000u, t.data_hold_ps, "data hold 13 ns (>= 10)");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(475u, t.read_cycle_ns, "read cycle 475 ns (>= 450)");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(362u, t.rdx_low_ns, "RDX low 362.5 ns (>= 355)");
    TEST_ASSERT_TRUE(lcd_bus_timing_ok(&t));
}

static void test_hclk3_would_break_the_data_hold(void)
{
    /* Why the kernel clock is PLL1Q, not HCLK3 [§8 Gotchas]. */
    lcd_bus_timing_t fast = lcd_bus_timing(lcd_fmc_btr1(), lcd_fmc_bwtr1(), 200000000u);
    TEST_ASSERT_FALSE(lcd_bus_timing_ok(&fast));
    lcd_bus_timing_t mhz100 = lcd_bus_timing(lcd_fmc_btr1(), lcd_fmc_bwtr1(), 100000000u);
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(10500u, mhz100.data_hold_ps, "100 MHz: the 10.5 ns ceiling");
}

/* ── Init sequence ──────────────────────────────────────────────────────── */

static void test_init_sequence_is_for_8080_mode(void)
{
    const lcd_init_cmd_t *f6 = lcd_init_find(0xF6);
    TEST_ASSERT_NOT_NULL(f6);
    TEST_ASSERT_EQUAL_UINT8(3, f6->n);
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x00, f6->p[2], "F6h byte 3 = 00: system interface, internal clock");
    TEST_ASSERT_NULL_MESSAGE(lcd_init_find(0xB0), "no B0h (RGB interface control)");

    const lcd_init_cmd_t *colmod = lcd_init_find(0x3A);
    TEST_ASSERT_NOT_NULL(colmod);
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x55, colmod->p[0], "COLMOD 55h: 16 bit/px");

    const lcd_init_cmd_t *te = lcd_init_find(0x35);
    TEST_ASSERT_NOT_NULL(te);
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x00, te->p[0], "TEON mode 1: V-blank only");

    const lcd_init_cmd_t *mad = lcd_init_find(0x36);
    TEST_ASSERT_NOT_NULL(mad);
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0x00, mad->p[0] & 0xE0u, "MADCTL MY/MX/MV clear: native order");
}

static void test_init_sequence_leaves_sleep_and_display_to_the_driver(void)
{
    /* Sleep Out and Display On follow timing rules the driver enforces. */
    TEST_ASSERT_NULL(lcd_init_find(0x11));
    TEST_ASSERT_NULL(lcd_init_find(0x29));
    for (unsigned i = 0; i < lcd_init_seq_len; i++)
        TEST_ASSERT_TRUE(lcd_init_seq[i].n <= LCD_INIT_MAX_PARAMS);
}

/* ── ID and data-line checks ────────────────────────────────────────────── */

static void test_id_check(void)
{
    uint16_t good[4]      = {0x00AA, 0x0000, 0x0093, 0x0041};
    uint16_t floating[4]  = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF};
    uint16_t high_bits[4] = {0x1200, 0xFF00, 0x7793, 0x0041};
    TEST_ASSERT_TRUE(lcd_id_ok(good));
    TEST_ASSERT_FALSE_MESSAGE(lcd_id_ok(floating), "an unplugged cable reads all ones");
    TEST_ASSERT_TRUE_MESSAGE(lcd_id_ok(high_bits), "only D[7:0] carry the ID");
}

static void test_signature_clashes(void)
{
    uint16_t sig[17][3];
    for (int k = 0; k < 17; k++) {
        sig[k][0] = (uint16_t)k;
        sig[k][1] = sig[k][2] = 0;
    }
    TEST_ASSERT_EQUAL_UINT32(0u, lcd_signature_clashes(sig, 17));
    sig[5][0] = sig[9][0];
    TEST_ASSERT_EQUAL_UINT32((1u << 5) | (1u << 9), lcd_signature_clashes(sig, 17));
}

/* ── Rotation ───────────────────────────────────────────────────────────── */

/* Fill a whole logical screen through the rotation and return what the
 * panel's GRAM would hold, so each pixel's landing place can be checked. */
static uint16_t s_gram[LCD_NATIVE_H][LCD_NATIVE_W];
static bool     s_hit[LCD_NATIVE_H][LCD_NATIVE_W]; /* written since gram_clear() */

static void gram_clear(uint8_t fill)
{
    memset(s_gram, fill, sizeof s_gram);
    memset(s_hit, 0, sizeof s_hit);
}

static unsigned gram_written(void)
{
    unsigned n = 0;
    for (unsigned y = 0; y < LCD_NATIVE_H; y++)
        for (unsigned x = 0; x < LCD_NATIVE_W; x++)
            n += s_hit[y][x];
    return n;
}

static void flush_to_gram(lcd_rect_t l, const uint16_t *px, lcd_rot_t rot, unsigned stride)
{
    static uint16_t stream[LCD_LOGICAL_W * LCD_LOGICAL_H];
    lcd_rect_t      n = lcd_native_rect(l, rot);
    lcd_rotate_copy(px, stride, l, rot, stream, 1);
    /* RAMWR fills the window row by row, columns inner. */
    unsigned i = 0;
    for (unsigned y = n.y0; y <= n.y1; y++)
        for (unsigned x = n.x0; x <= n.x1; x++) {
            s_gram[y][x] = stream[i++];
            s_hit[y][x]  = true;
        }
}

static uint16_t tag(unsigned x, unsigned y) { return (uint16_t)(y * LCD_LOGICAL_W + x); }

static void check_rotation(lcd_rot_t rot)
{
    /* A 7 × 3 strip at (100, 50): every logical pixel lands where the
     * mapping says, and nothing else in GRAM is touched. */
    lcd_rect_t l = {100, 50, 106, 52};
    uint16_t   px[21];
    for (unsigned y = 0; y < 3; y++)
        for (unsigned x = 0; x < 7; x++)
            px[y * 7 + x] = tag(100 + x, 50 + y);
    gram_clear(0xFF);
    flush_to_gram(l, px, rot, 7);

    for (unsigned y = 50; y <= 52; y++)
        for (unsigned x = 100; x <= 106; x++) {
            unsigned nx = rot == LCD_ROT_CCW ? y : LCD_NATIVE_W - 1u - y;
            unsigned ny = rot == LCD_ROT_CCW ? LCD_NATIVE_H - 1u - x : x;
            TEST_ASSERT_EQUAL_UINT16(tag(x, y), s_gram[ny][nx]);
        }
    TEST_ASSERT_EQUAL_UINT_MESSAGE(21u, gram_written(), "only the strip's 21 pixels written");
}

static void test_rotation_ccw(void) { check_rotation(LCD_ROT_CCW); }
static void test_rotation_cw(void) { check_rotation(LCD_ROT_CW); }

/* First light (2026-12-19): the picture under LCD_ROT_CCW was 180° off in
 * the case, so the screen's top-left must go to native (239, 0), not
 * (0, 319). */
static void test_case_rotation_puts_top_left_at_native_239_0(void)
{
    lcd_rect_t n = lcd_native_rect((lcd_rect_t){0, 0, 0, 0}, LCD_ROTATION);
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(LCD_NATIVE_W - 1u, n.x0, "native column");
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(0u, n.y0, "native row");
}

static void test_full_screen_window_is_the_whole_panel(void)
{
    lcd_rect_t full = {0, 0, LCD_LOGICAL_W - 1u, LCD_LOGICAL_H - 1u};
    for (int r = 0; r < 2; r++) {
        lcd_rect_t n = lcd_native_rect(full, (lcd_rot_t)r);
        TEST_ASSERT_EQUAL_UINT16(0, n.x0);
        TEST_ASSERT_EQUAL_UINT16(LCD_NATIVE_W - 1u, n.x1);
        TEST_ASSERT_EQUAL_UINT16(0, n.y0);
        TEST_ASSERT_EQUAL_UINT16(LCD_NATIVE_H - 1u, n.y1);
    }
}

static void test_ccw_matches_the_prototype(void)
{
    /* The prototype's flush: logical (x, y) -> framebuffer[(319 - x) * 240 + y]. */
    lcd_rect_t l  = {0, 0, 0, 0};
    uint16_t   px = 0xABCD;
    gram_clear(0);
    flush_to_gram(l, &px, LCD_ROT_CCW, 1);
    TEST_ASSERT_EQUAL_HEX16(0xABCD, s_gram[319][0]);
}

static void test_fifo_destination_gets_every_pixel_in_order(void)
{
    /* dst_step 0, as for the FMC data register: the last write wins. */
    lcd_rect_t        l     = {10, 20, 12, 20};
    uint16_t          px[3] = {1, 2, 3};
    volatile uint16_t reg   = 0;
    lcd_rotate_copy(px, 3, l, LCD_ROT_CCW, &reg, 0);
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(1, reg, "CCW writes logical x high to low: x = 10 last");
}

/* ── The full frame (Lcd_FlushFrame) ────────────────────────────────────── */

static void test_logical_rect_inverts_native_rect(void)
{
    static const lcd_rect_t rects[] = {
        {0, 0, LCD_LOGICAL_W - 1u, LCD_LOGICAL_H - 1u},
        {0, 0, 0, 0},
        {319, 239, 319, 239},
        {100, 50, 106, 52},
        {7, 200, 300, 201},
    };
    for (int r = 0; r < 2; r++)
        for (size_t i = 0; i < sizeof rects / sizeof rects[0]; i++) {
            lcd_rect_t back = lcd_logical_rect(lcd_native_rect(rects[i], (lcd_rot_t)r), (lcd_rot_t)r);
            TEST_ASSERT_EQUAL_MEMORY(&rects[i], &back, sizeof back);
        }
}

/* A whole logical frame, each pixel tagged with its place. */
static uint16_t s_frame[LCD_LOGICAL_H][LCD_LOGICAL_W];

typedef struct {
    lcd_rot_t  rot;
    uint32_t   max_px;
    unsigned   chunks;
    lcd_rect_t first, last; /* the first window, and the one before, to check the order */
} chunk_check_t;

/* What lcd.c does with each window: rotate that part of the frame into a
 * buffer in RAMWR order, and the panel takes it. */
static void send_chunk(lcd_rect_t n, void *ctx)
{
    chunk_check_t *c = ctx;
    uint32_t       w = n.x1 - n.x0 + 1u, h = n.y1 - n.y0 + 1u;
    TEST_ASSERT_TRUE_MESSAGE(w * h <= c->max_px || h == 1u, "a chunk fits the buffer, or is one row");
    if (c->chunks > 0) {
        TEST_ASSERT_EQUAL_UINT16_MESSAGE(c->last.y1 + 1u, n.y0, "rows in the panel's scan order, none skipped");
        TEST_ASSERT_EQUAL_UINT16(c->last.x0, n.x0);
        TEST_ASSERT_EQUAL_UINT16(c->last.x1, n.x1);
    }
    if (c->chunks == 0) c->first = n;
    c->last = n;
    c->chunks++;

    lcd_rect_t l = lcd_logical_rect(n, c->rot);
    flush_to_gram(l, &s_frame[l.y0][l.x0], c->rot, LCD_LOGICAL_W);
}

static void check_frame_region(lcd_rot_t rot, lcd_rect_t l, uint32_t max_px)
{
    for (unsigned y = 0; y < LCD_LOGICAL_H; y++)
        for (unsigned x = 0; x < LCD_LOGICAL_W; x++)
            s_frame[y][x] = tag(x, y);
    gram_clear(0xFF);

    lcd_rect_t    n = lcd_native_rect(l, rot);
    chunk_check_t c = {rot, max_px, 0, {0, 0, 0, 0}, {0, 0, 0, 0}};
    lcd_native_chunks(n, max_px, send_chunk, &c);
    TEST_ASSERT_NOT_EQUAL_UINT(0u, c.chunks);
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(n.y0, c.first.y0, "from the window's first row");
    TEST_ASSERT_EQUAL_UINT16(n.x0, c.first.x0);
    TEST_ASSERT_EQUAL_UINT16(n.x1, c.first.x1);
    TEST_ASSERT_EQUAL_UINT16_MESSAGE(n.y1, c.last.y1, "to its last");

    TEST_ASSERT_EQUAL_UINT_MESSAGE((l.x1 - l.x0 + 1u) * (l.y1 - l.y0 + 1u), gram_written(), "the region, nothing else");
    for (unsigned y = l.y0; y <= l.y1; y++)
        for (unsigned x = l.x0; x <= l.x1; x++) {
            unsigned nx = rot == LCD_ROT_CCW ? y : LCD_NATIVE_W - 1u - y;
            unsigned ny = rot == LCD_ROT_CCW ? LCD_NATIVE_H - 1u - x : x;
            TEST_ASSERT_EQUAL_UINT16(tag(x, y), s_gram[ny][nx]);
        }
}

/* Any region of the frame reaches the panel whole, in its rows' order. */
static void test_frame_regions_reach_the_panel(void)
{
    static const lcd_rect_t rects[] = {
        {0, 0, LCD_LOGICAL_W - 1u, LCD_LOGICAL_H - 1u}, /* the whole screen */
        {37, 11, 301, 200},                             /* most of it */
        {308, 2, 317, 15},                              /* the busy box */
        {5, 239, 5, 239},                               /* one pixel */
    };
    for (int r = 0; r < 2; r++)
        for (size_t i = 0; i < sizeof rects / sizeof rects[0]; i++)
            check_frame_region((lcd_rot_t)r, rects[i], 3200u);
}

/* A buffer smaller than one row still sends one row at a time. */
static void test_chunks_of_one_row(void)
{
    check_frame_region(LCD_ROT_CCW, (lcd_rect_t){0, 0, 319, 239}, 100u);
}

/* ── Test pattern ───────────────────────────────────────────────────────── */

static void test_pattern_corners_and_frame(void)
{
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(0xF800, lcd_pattern_px(5, 5), "red top-left");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(0x07E0, lcd_pattern_px(314, 5), "green top-right");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(0x001F, lcd_pattern_px(5, 234), "blue bottom-left");
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(0xFFE0, lcd_pattern_px(314, 234), "yellow bottom-right");
    for (unsigned x = 0; x < LCD_LOGICAL_W; x++) {
        TEST_ASSERT_EQUAL_HEX16(0xFFFF, lcd_pattern_px(x, 0));
        TEST_ASSERT_EQUAL_HEX16(0xFFFF, lcd_pattern_px(x, LCD_LOGICAL_H - 1u));
    }
    for (unsigned y = 0; y < LCD_LOGICAL_H; y++) {
        TEST_ASSERT_EQUAL_HEX16(0xFFFF, lcd_pattern_px(0, y));
        TEST_ASSERT_EQUAL_HEX16(0xFFFF, lcd_pattern_px(LCD_LOGICAL_W - 1u, y));
    }
    TEST_ASSERT_NOT_EQUAL_MESSAGE(0xFFFF, lcd_pattern_px(1, 100), "the frame is one pixel wide");
}

/* The first white pixel of a row inside the strips, past the corner squares. */
static unsigned step_x(unsigned y)
{
    for (unsigned x = 24; x < LCD_LOGICAL_W - 24u; x++)
        if (lcd_pattern_px(x, y) == 0xFFFF) return x;
    return 0;
}

/* A strip's background: x = 26 is past the corner squares and before the
 * first step. */
static uint16_t grey(unsigned y) { return lcd_pattern_px(26, y); }

static void test_pattern_every_strip_differs_from_the_two_before(void)
{
    /* A stale strip comes from the same buffer, two strips back; a repeated
     * one is the strip before. Both must look different. */
    unsigned strips = LCD_LOGICAL_H / LCD_PATTERN_STRIP;
    for (unsigned s = 0; s < strips; s++) {
        unsigned y = s * LCD_PATTERN_STRIP + LCD_PATTERN_STRIP / 2u;
        TEST_ASSERT_NOT_EQUAL_MESSAGE(0u, step_x(y), "every strip has a step");
        if (s == 0) continue;
        TEST_ASSERT_EQUAL_UINT_MESSAGE(step_x(y - LCD_PATTERN_STRIP) + 11u, step_x(y), "a staircase");
        TEST_ASSERT_NOT_EQUAL_MESSAGE(grey(y - LCD_PATTERN_STRIP), grey(y), "the strip above is another grey");
        if (s >= 2)
            TEST_ASSERT_NOT_EQUAL_MESSAGE(grey(y - 2u * LCD_PATTERN_STRIP), grey(y),
                                          "so is the one two above (the same buffer)");
        for (unsigned k = 0; k < LCD_PATTERN_STRIP; k++) {
            unsigned yk = s * LCD_PATTERN_STRIP + k;
            if (yk == 0 || yk == LCD_LOGICAL_H - 1u) continue; /* the frame */
            TEST_ASSERT_EQUAL_HEX16_MESSAGE(grey(y), grey(yk), "one grey for the whole strip");
        }
    }
}

static void test_pattern_through_the_rotation_lands_in_the_panels_corners(void)
{
    /* Sent as the console sends it, in 10-row strips: logical top-right is
     * native (0, 0) for CCW, bottom-left for CW. */
    static uint16_t strip[LCD_LOGICAL_W * LCD_PATTERN_STRIP];
    for (int r = 0; r < 2; r++) {
        gram_clear(0);
        for (unsigned y0 = 0; y0 < LCD_LOGICAL_H; y0 += LCD_PATTERN_STRIP) {
            for (unsigned y = 0; y < LCD_PATTERN_STRIP; y++)
                for (unsigned x = 0; x < LCD_LOGICAL_W; x++)
                    strip[y * LCD_LOGICAL_W + x] = lcd_pattern_px(x, y0 + y);
            lcd_rect_t l = {0, (uint16_t)y0, LCD_LOGICAL_W - 1u, (uint16_t)(y0 + LCD_PATTERN_STRIP - 1u)};
            flush_to_gram(l, strip, (lcd_rot_t)r, LCD_LOGICAL_W);
        }
        uint16_t at_origin = s_gram[5][5];
        TEST_ASSERT_EQUAL_HEX16_MESSAGE(r == LCD_ROT_CCW ? 0x07E0 : 0x001F, at_origin,
                                        "native (0, 0): green for CCW, blue for CW");
        TEST_ASSERT_EQUAL_HEX16_MESSAGE(r == LCD_ROT_CCW ? 0x001F : 0x07E0, s_gram[LCD_NATIVE_H - 6u][LCD_NATIVE_W - 6u],
                                        "and the opposite corner");
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_bcr1_fields);
    RUN_TEST(test_timing_registers);
    RUN_TEST(test_bus_timing_inside_panel_limits_at_80_mhz);
    RUN_TEST(test_hclk3_would_break_the_data_hold);
    RUN_TEST(test_init_sequence_is_for_8080_mode);
    RUN_TEST(test_init_sequence_leaves_sleep_and_display_to_the_driver);
    RUN_TEST(test_id_check);
    RUN_TEST(test_signature_clashes);
    RUN_TEST(test_rotation_ccw);
    RUN_TEST(test_rotation_cw);
    RUN_TEST(test_case_rotation_puts_top_left_at_native_239_0);
    RUN_TEST(test_full_screen_window_is_the_whole_panel);
    RUN_TEST(test_ccw_matches_the_prototype);
    RUN_TEST(test_fifo_destination_gets_every_pixel_in_order);
    RUN_TEST(test_logical_rect_inverts_native_rect);
    RUN_TEST(test_frame_regions_reach_the_panel);
    RUN_TEST(test_chunks_of_one_row);
    RUN_TEST(test_pattern_corners_and_frame);
    RUN_TEST(test_pattern_every_strip_differs_from_the_two_before);
    RUN_TEST(test_pattern_through_the_rotation_lands_in_the_panels_corners);
    return UNITY_END();
}
