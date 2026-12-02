/*
 * lcd.c — program 4: ILI9341 panel over the FMC (8080-I, 16-bit, bank 1 NE1).
 *
 * Rules [IC_GUIDE §8 Firmware]: FMC kernel clock 80 MHz from PLL1Q (clock.c);
 * mode A, write 2/3, read 8/29 (lcd_logic.c); MPU Device region over the bank
 * (clock.c mpu_init); only aligned 16-bit accesses through volatile pointers,
 * never memcpy or byte stores; __DSB() before RESX changes and delays; pins
 * AF12 at speed 01; hardware reset at every init; F6h = 01 00 00, no B0h,
 * COLMOD 55h; backlight only after the first frame.
 */
#include "lcd.h"
#include "lcd_logic.h"
#include "backlight.h"
#include "board.h"
#include "gpio.h"
#include "tick.h"
#include "console.h"

#define LCD_CMD (*(volatile uint16_t *)LCD_CMD_ADDR)
#define LCD_DAT (*(volatile uint16_t *)LCD_DATA_ADDR)

#define PANEL_W 240     /* native portrait: the panel scans 320 lines of 240 */
#define PANEL_H 320

static bool s_hw_ready;
static bool s_inited;
static uint32_t s_reset_ms;

static void hw_init(void)
{
    if (s_hw_ready) return;
    RCC->AHB3ENR |= RCC_AHB3ENR_FMCEN;
    (void)RCC->AHB3ENR;

    /* Data and control on AF12, speed 01 (medium): speed 00 edges are
     * 13–17 ns against the panel's 15 ns limit [IC_GUIDE §8 Gotchas
     * "Use GPIO speed 01", Firmware rule 4]. No pulls. */
    gpio_af_mask(GPIOD, LCD_FMC_PORTD_PINS, LCD_FMC_AF, GPIO_SPEED_MEDIUM);
    gpio_af_mask(GPIOE, LCD_FMC_PORTE_PINS, LCD_FMC_AF, GPIO_SPEED_MEDIUM);

    /* RESX: push-pull, starts high (carrier R1 already holds it high). */
    gpio_output(PIN_LCD_RESX, true, GPIO_PP, GPIO_SPEED_LOW);

    FMC_Bank1_R->BTCR[1]  = lcd_fmc_btr1();
    FMC_Bank1E_R->BWTR[0] = lcd_fmc_bwtr1();
    FMC_Bank1_R->BTCR[0]  = lcd_fmc_bcr1();   /* FMCEN last: enables the FMC */
    __DSB();
    s_hw_ready = true;
}

static inline void cmd(uint8_t c) { LCD_CMD = c; }
static inline void dat(uint16_t d) { LCD_DAT = d; }
static inline uint16_t rd(void) { return LCD_DAT; }

static void cmd_params(uint8_t c, const uint8_t *p, int n)
{
    cmd(c);
    for (int i = 0; i < n; i++) dat(p[i]);
}

void lcd_hw_reset(void)
{
    hw_init();
    /* RESX low ≥ 10 µs (1 ms used), then 5 ms before any command. R1 holds
     * RESX high at power-up, so this reset is required, not optional
     * [IC_GUIDE §8 Timing "Hardware reset", Gotchas "RESX is held high by R1",
     * Firmware rule 5]. */
    __DSB();
    gpio_write(PIN_LCD_RESX, false);
    delay_ms(1);
    gpio_write(PIN_LCD_RESX, true);
    s_reset_ms = millis();
    delay_ms(5);
    s_inited = false;
}

bool lcd_read_id(uint16_t out[4])
{
    /* RDID4 (D3h): dummy, 00h, 93h, 41h on D[7:0] [IC_GUIDE §8 Firmware rule 5]. */
    cmd(0xD3);
    for (int i = 0; i < 4; i++) out[i] = rd();
    return lcd_id_ok(out);
}

static void set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    cmd(0x2A); dat(x0 >> 8); dat(x0 & 0xFF); dat(x1 >> 8); dat(x1 & 0xFF);   /* CASET */
    cmd(0x2B); dat(y0 >> 8); dat(y0 & 0xFF); dat(y1 >> 8); dat(y1 & 0xFF);   /* PASET */
}

static void init_registers(void)
{
    /* Power, VCOM and gamma values from EastRising's 8080-16bit demo for the
     * ER-TFT028A2-4 (_reference/datasheets/ER-TFT028A2-4_buydisplay/
     * ER-TFT028A2-4_8051_Tutorial.zip), as IC_GUIDE §8 Gotchas asks ("start
     * from EastRising's sample init"). Deviations, all from IC_GUIDE §8:
     * F6h = 01 00 00 (the demo sends 01 1D), no B0h, TEON added. */
    static const uint8_t pwr_b[]   = { 0x00, 0xC3, 0x30 };
    static const uint8_t pwr_seq[] = { 0x64, 0x03, 0x12, 0x81 };
    static const uint8_t drv_a[]   = { 0x85, 0x10, 0x79 };
    static const uint8_t pwr_a[]   = { 0x39, 0x2C, 0x00, 0x34, 0x02 };
    static const uint8_t pump[]    = { 0x20 };
    static const uint8_t drv_b[]   = { 0x00, 0x00 };
    static const uint8_t pwr1[]    = { 0x22 };
    static const uint8_t pwr2[]    = { 0x11 };
    static const uint8_t vcom1[]   = { 0x3A, 0x1C };
    static const uint8_t vcom2[]   = { 0xA9 };
    static const uint8_t madctl[]  = { 0x08 };              /* BGR, native portrait */
    static const uint8_t colmod[]  = { 0x55 };              /* 16 bit/px */
    static const uint8_t frmctr[]  = { 0x00, 0x1B };        /* 70 Hz */
    static const uint8_t dfc[]     = { 0x0A, 0xA2 };
    static const uint8_t ifctl[]   = { 0x01, 0x00, 0x00 };  /* system interface, internal clock */
    static const uint8_t g3[]      = { 0x00 };
    static const uint8_t gamma[]   = { 0x01 };
    static const uint8_t pgam[]    = { 0x0F, 0x3F, 0x2F, 0x0C, 0x10, 0x0A, 0x53, 0xD5,
                                       0x40, 0x0A, 0x13, 0x03, 0x08, 0x03, 0x00 };
    static const uint8_t ngam[]    = { 0x00, 0x00, 0x10, 0x03, 0x0F, 0x05, 0x2C, 0xA2,
                                       0x3F, 0x05, 0x0E, 0x0C, 0x37, 0x3C, 0x0F };
    static const uint8_t teon[]    = { 0x00 };              /* TE mode 1: V-blank only */

    cmd_params(0xCF, pwr_b, 3);
    cmd_params(0xED, pwr_seq, 4);
    cmd_params(0xE8, drv_a, 3);
    cmd_params(0xCB, pwr_a, 5);
    cmd_params(0xF7, pump, 1);
    cmd_params(0xEA, drv_b, 2);
    cmd_params(0xC0, pwr1, 1);
    cmd_params(0xC1, pwr2, 1);
    cmd_params(0xC5, vcom1, 2);
    cmd_params(0xC7, vcom2, 1);
    cmd_params(0x36, madctl, 1);
    cmd_params(0x3A, colmod, 1);
    cmd_params(0xB1, frmctr, 2);
    cmd_params(0xB6, dfc, 2);
    cmd_params(0xF6, ifctl, 3);
    cmd_params(0xF2, g3, 1);
    cmd_params(0x26, gamma, 1);
    cmd_params(0xE0, pgam, 15);
    cmd_params(0xE1, ngam, 15);
    cmd(0x21);                       /* INVON: the vendor demo uses it for this IPS panel */
    cmd_params(0x35, teon, 1);
}

static void fill_rect(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t c)
{
    set_window(x0, y0, x1, y1);
    cmd(0x2C);                                           /* RAMWR */
    uint32_t n = (uint32_t)(x1 - x0 + 1) * (uint32_t)(y1 - y0 + 1);
    for (uint32_t i = 0; i < n; i++) dat(c);
    __DSB();
}

/* Colour bars, top to bottom (native portrait rows): red, green, blue, white,
 * black, yellow, cyan, magenta; with a one-pixel white frame. */
static const uint16_t s_bars[8] = { 0xF800, 0x07E0, 0x001F, 0xFFFF, 0x0000, 0xFFE0, 0x07FF, 0xF81F };
static const char *const s_bar_names[8] = { "red", "green", "blue", "white", "black", "yellow", "cyan", "magenta" };

static void draw_bars(void)
{
    for (int b = 0; b < 8; b++)
        fill_rect(0, (uint16_t)(b * 40), PANEL_W - 1, (uint16_t)(b * 40 + 39), s_bars[b]);
    fill_rect(0, 0, PANEL_W - 1, 0, 0xFFFF);
    fill_rect(0, PANEL_H - 1, PANEL_W - 1, PANEL_H - 1, 0xFFFF);
    fill_rect(0, 0, 0, PANEL_H - 1, 0xFFFF);
    fill_rect(PANEL_W - 1, 0, PANEL_W - 1, PANEL_H - 1, 0xFFFF);
}

bool lcd_init_and_test(int backlight_edges)
{
    uint16_t id[4];
    lcd_hw_reset();
    bool id_ok = lcd_read_id(id);
    con_printf("panel ID (D3h): %04X %04X %04X %04X -> %s\n", id[0], id[1], id[2], id[3],
               id_ok ? "ILI9341 OK" : "MISMATCH (expect xx 00 93 41)");
    if (!id_ok) {
        con_puts("  FFC unplugged or mis-seated, wrong cable type, or a control line open\n"
                 "  [IC_GUIDE §8 Firmware rule 5]. Carrying on anyway, so the bus can be scoped.\n");
    }
    init_registers();
    /* Sleep Out only ≥ 120 ms after the reset, then 5 ms [IC_GUIDE §8 Timing]. */
    while ((uint32_t)(millis() - s_reset_ms) < 125u) delay_ms(1);
    cmd(0x11);
    delay_ms(5);
    draw_bars();                     /* first frame before Display On / backlight */
    cmd(0x29);                       /* Display On */
    __DSB();
    s_inited = true;
    con_puts("test pattern: 8 bars of 40 lines from panel row 0 (the edge the panel scans first):\n  ");
    for (int b = 0; b < 8; b++) con_printf("%s%s", s_bar_names[b], b < 7 ? ", " : "\n");
    con_puts("  with a 1-pixel white frame. Note which physical edge the red bar is at (decides MADCTL\n"
             "  for the port). Red shown as blue = BGR wrong; colours inverted = INVON wrong.\n");
    if (backlight_edges > 0) {
        /* Backlight only after the first frame [IC_GUIDE §6 Firmware rule 4]. */
        backlight_set(backlight_edges);
        con_printf("backlight on: %d edges\n", backlight_edges);
    }
    return id_ok;
}

bool lcd_fill(uint16_t rgb565)
{
    if (!s_inited) { con_puts("run \"lcd\" first\n"); return false; }
    fill_rect(0, 0, PANEL_W - 1, PANEL_H - 1, rgb565);
    return true;
}

/* Data-line test: write 0 and each single bit (1 << k) into 17 pixels, read
 * each back with RAMRD (2Eh), and check that the 17 read-back signatures are
 * all different. An open or stuck line makes two patterns read back alike;
 * so does a short between two lines. This doesn't depend on the (undocumented)
 * 16-bit read packing [IC_GUIDE §8 Still to verify 2]. */
bool lcd_bus_test(void)
{
    if (!s_inited) { con_puts("run \"lcd\" first\n"); return false; }
    uint16_t sig[17][3];
    for (int k = 0; k < 17; k++) {
        uint16_t v = (k == 0) ? 0u : (uint16_t)(1u << (k - 1));
        uint16_t x = (uint16_t)(10 + k * 2), y = 300;
        fill_rect(x, y, x, y, v);
        set_window(x, y, x, y);
        cmd(0x2E);                   /* RAMRD */
        (void)rd();                  /* dummy read */
        for (int w = 0; w < 3; w++) sig[k][w] = rd();
    }
    uint32_t bad = lcd_signature_clashes(sig, 17);
    for (int k = 0; k < 17; k++) {
        con_printf("  wrote %04X -> read %04X %04X %04X%s\n", k ? (1u << (k - 1)) : 0u,
                   sig[k][0], sig[k][1], sig[k][2], (bad >> k) & 1u ? "   <-- same as another" : "");
    }
    if (!bad) {
        con_puts("data lines: all 16 distinguishable (no open, stuck or shorted line)\n");
        return true;
    }
    con_puts("data lines: some patterns read back alike. If EVERY read is identical while the\n"
             "  ID read works, suspect GRAM read timing (t_RCSFM), not wiring [IC_GUIDE §8 Timing].\n"
             "  Otherwise the marked bits (D0 = 0001 ... D15 = 8000) point at the line.\n");
    return false;
}

void lcd_off(void)
{
    /* Off: backlight off first, then Display Off, Sleep In, and 120 ms for
     * Sleep In to finish [IC_GUIDE §8 Firmware rule 8, §6 Gotchas]. */
    backlight_off();
    if (!s_hw_ready) return;
    cmd(0x28);
    cmd(0x10);
    __DSB();
    delay_ms(120);
    s_inited = false;
}

void lcd_print_timing(void)
{
    lcd_bus_timing_t t = lcd_bus_timing(lcd_fmc_btr1(), lcd_fmc_bwtr1(), LCD_FMC_KER_HZ);
    con_printf("FMC at %lu MHz: write cycle %lu ns, WRX low %lu, high %lu, data hold %lu.%lu ns; "
               "read cycle %lu ns, RDX low %lu, high %lu -> %s\n",
               (unsigned long)(LCD_FMC_KER_HZ / 1000000u), (unsigned long)t.write_cycle_ns,
               (unsigned long)t.wrx_low_ns, (unsigned long)t.wrx_high_ns,
               (unsigned long)(t.data_hold_ps / 1000u), (unsigned long)((t.data_hold_ps % 1000u) / 100u),
               (unsigned long)t.read_cycle_ns, (unsigned long)t.rdx_low_ns, (unsigned long)t.rdx_high_ns,
               lcd_bus_timing_ok(&t) ? "inside ILI9341 limits" : "OUTSIDE ILI9341 limits");
}

bool lcd_te_seen(uint32_t window_ms, uint32_t *edges)
{
    /* Count TE rising edges by polling PD6 (≈ 70 Hz after TEON, ≥ 1 ms high)
     * [IC_GUIDE §8 Timing "TE", Still to verify 5]. */
    uint32_t n = 0, start = millis();
    bool last = gpio_read(PIN_LCD_TE);
    while ((uint32_t)(millis() - start) < window_ms) {
        bool now = gpio_read(PIN_LCD_TE);
        if (now && !last) n++;
        last = now;
    }
    *edges = n;
    return n > 0;
}
