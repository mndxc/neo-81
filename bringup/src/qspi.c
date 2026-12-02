/*
 * qspi.c — program 6: W25Q128JV on QUADSPI bank 1, indirect mode only.
 *
 * Rules [IC_GUIDE §5 Firmware]: ES0392 2.7.4 sequence after every reset,
 * interrupts masked (rule 1); ≈ 50 MHz with SSHIFT off (rule 1, Gotchas "Read
 * timing doesn't close at 100 MHz without SSHIFT"); FSIZE 23; CSHT ≥ 50 ns;
 * GPIO speed medium; AF9 except PB6 NCS on AF10; boot sequence ABh → BUSY → SUS
 * → 66h/99h → JEDEC/status (rule 2); no dummy cycles on writes (2.7.1), never
 * an instruction-less command (2.7.2), never CCR = 0 (2.7.3) (rule 3); never
 * write the status registers (rule 4); no erase/program unless on USB power
 * (rule 7, see qspi_test).
 */
#include <string.h>
#include "qspi.h"
#include "qspi_logic.h"
#include "bq25895.h"
#include "board.h"
#include "gpio.h"
#include "tick.h"
#include "console.h"

/* QUADSPI_CCR field values (RM0433 QUADSPI_CCR) */
#define M_NONE   0u
#define M_SINGLE 1u
#define M_QUAD   3u
#define FMODE_WRITE 0u
#define FMODE_READ  1u
#define ADSIZE_24   2u

#define TEST_ADDR 0x00FFF000u   /* the last 4 KB sector: bring-up's scratch area */

static bool s_ready;

static void errata_2_7_4(void)
{
    /* ES0392 2.7.4 "QUADSPI internal timing criticality", ST's code as given.
     * The second CR write must land < 127 kernel clocks after the first CCR
     * write: interrupts masked [IC_GUIDE §5 Firmware rule 1]. */
    __disable_irq();
    QUADSPI->CR = 0;
    while (QUADSPI->SR & QUADSPI_SR_BUSY) { }
    QUADSPI->CR = 0xFF000001u;
    QUADSPI->CCR = 0x20000000u;
    QUADSPI->CCR = 0x20000000u;
    QUADSPI->CR = 0;
    while (QUADSPI->SR & QUADSPI_SR_BUSY) { }
    __enable_irq();
}

static void hw_init(void)
{
    if (s_ready) return;
    RCC->AHB3ENR |= RCC_AHB3ENR_QSPIEN;
    (void)RCC->AHB3ENR;
    /* Speed medium, no pulls (R15 holds NCS high; QE = 1 so IO2/IO3 need no
     * pull-ups) [IC_GUIDE §5 Parts R15, Firmware]. */
    gpio_af(PIN_QSPI_CLK, 9,  GPIO_PP, GPIO_NOPULL, GPIO_SPEED_MEDIUM);
    gpio_af(PIN_QSPI_NCS, 10, GPIO_PP, GPIO_NOPULL, GPIO_SPEED_MEDIUM);
    gpio_af(PIN_QSPI_IO0, 9,  GPIO_PP, GPIO_NOPULL, GPIO_SPEED_MEDIUM);
    gpio_af(PIN_QSPI_IO1, 9,  GPIO_PP, GPIO_NOPULL, GPIO_SPEED_MEDIUM);
    gpio_af(PIN_QSPI_IO2, 9,  GPIO_PP, GPIO_NOPULL, GPIO_SPEED_MEDIUM);
    gpio_af(PIN_QSPI_IO3, 9,  GPIO_PP, GPIO_NOPULL, GPIO_SPEED_MEDIUM);

    errata_2_7_4();

    /* 200 MHz / 4 = 50 MHz, SSHIFT = 0, FIFO threshold 1 byte, mode 0 clock. */
    QUADSPI->DCR = (QSPI_FSIZE << QUADSPI_DCR_FSIZE_Pos) | (QSPI_CSHT << QUADSPI_DCR_CSHT_Pos);
    QUADSPI->CR = (QSPI_PRESCALER << QUADSPI_CR_PRESCALER_Pos) | QUADSPI_CR_EN;
    s_ready = true;
}

static uint32_t ccr(uint32_t instr, uint32_t imode, uint32_t admode, uint32_t dmode,
                    uint32_t dcyc, uint32_t abmode, uint32_t fmode)
{
    return (fmode << QUADSPI_CCR_FMODE_Pos) | (dmode << QUADSPI_CCR_DMODE_Pos) |
           (dcyc << QUADSPI_CCR_DCYC_Pos) | (0u << QUADSPI_CCR_ABSIZE_Pos) |
           (abmode << QUADSPI_CCR_ABMODE_Pos) | (ADSIZE_24 << QUADSPI_CCR_ADSIZE_Pos) |
           (admode << QUADSPI_CCR_ADMODE_Pos) | (imode << QUADSPI_CCR_IMODE_Pos) | instr;
}

static bool wait_done(uint32_t timeout_us)
{
    bool ok = wait_bits(&QUADSPI->SR, QUADSPI_SR_TCF, QUADSPI_SR_TCF, timeout_us);
    QUADSPI->FCR = QUADSPI_FCR_CTCF;
    wait_bits(&QUADSPI->SR, QUADSPI_SR_BUSY, 0, timeout_us);
    return ok;
}

/* Instruction only (single line). */
static bool qcmd(uint8_t instr)
{
    QUADSPI->CCR = ccr(instr, M_SINGLE, M_NONE, M_NONE, 0, M_NONE, FMODE_WRITE);
    return wait_done(1000);
}

static bool qread(uint8_t instr, uint32_t imode, bool has_addr, uint32_t addr, uint32_t admode,
                  uint32_t dmode, uint32_t dcyc, bool mode_byte, uint8_t *buf, uint32_t n)
{
    QUADSPI->DLR = n - 1u;
    QUADSPI->ABR = 0xF0u;   /* M7–M0 = Fxh: continuous read mode never starts [IC_GUIDE §5 rule 3] */
    QUADSPI->CCR = ccr(instr, imode, has_addr ? admode : M_NONE, dmode, dcyc,
                       mode_byte ? M_QUAD : M_NONE, FMODE_READ);
    if (has_addr) QUADSPI->AR = addr;
    volatile uint8_t *dr = (volatile uint8_t *)&QUADSPI->DR;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t start = cycles();
        while (!(QUADSPI->SR & QUADSPI_SR_FLEVEL)) {               /* a byte in the FIFO */
            if ((uint32_t)(cycles() - start) > g_cpu_hz / 100u) {  /* 10 ms */
                QUADSPI->CR |= QUADSPI_CR_ABORT;
                return false;
            }
        }
        buf[i] = *dr;
    }
    return wait_done(10000);
}

static bool qwrite(uint8_t instr, uint32_t addr, uint32_t dmode, const uint8_t *buf, uint32_t n)
{
    /* No dummy cycles on any write (ES0392 2.7.1). */
    QUADSPI->DLR = n - 1u;
    QUADSPI->CCR = ccr(instr, M_SINGLE, M_SINGLE, dmode, 0, M_NONE, FMODE_WRITE);
    QUADSPI->AR = addr;
    volatile uint8_t *dr = (volatile uint8_t *)&QUADSPI->DR;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t start = cycles();
        while (!(QUADSPI->SR & QUADSPI_SR_FTF)) {
            if ((uint32_t)(cycles() - start) > g_cpu_hz / 100u) return false;
        }
        *dr = buf[i];
    }
    return wait_done(10000);
}

static bool read_reg(uint8_t instr, uint8_t *v)
{
    return qread(instr, M_SINGLE, false, 0, M_NONE, M_SINGLE, 0, false, v, 1);
}

static bool wait_not_busy(uint32_t timeout_ms)
{
    uint32_t start = millis();
    uint8_t sr1 = 0xFF;
    do {
        if (!read_reg(0x05, &sr1)) return false;
        if (!(sr1 & W25_SR1_BUSY)) return true;
        delay_ms(1);
    } while ((uint32_t)(millis() - start) < timeout_ms);
    return false;
}

bool qspi_boot(qspi_info_t *info)
{
    memset(info, 0, sizeof *info);
    hw_init();
    /* The flash may be in any state after an MCU reset: power-down, still
     * erasing, suspended [IC_GUIDE §5 Gotchas "+3V3 never turns off",
     * Firmware rule 2]. */
    qcmd(0xAB);                                  /* release power-down */
    delay_us(5);                                 /* ≥ 3 µs (t_RES1) */
    info->busy_cleared = wait_not_busy(2000);    /* a 64 KB erase someone started */
    uint8_t sr2 = 0;
    read_reg(0x35, &sr2);
    if (sr2 & W25_SR2_SUS) {
        info->was_suspended = true;
        qcmd(0x7A);                              /* resume, then BUSY again */
        wait_not_busy(2000);
    }
    /* Reset only once BUSY = 0: a reset mid-erase corrupts it [IC_GUIDE §5
     * Gotchas "A reset command during an erase corrupts it"]. */
    qcmd(0x66);
    qcmd(0x99);
    delay_us(40);                                /* ≥ 30 µs (t_RST) */
    qread(0x9F, M_SINGLE, false, 0, M_NONE, M_SINGLE, 0, false, info->jedec, 3);
    read_reg(0x05, &info->sr1);
    read_reg(0x35, &info->sr2);
    read_reg(0x15, &info->sr3);
    info->id = w25_check_jedec(info->jedec);
    return info->id == W25_ID_OK && (info->sr2 & W25_SR2_QE);
}

void qspi_print_info(const qspi_info_t *in)
{
    con_printf("QUADSPI at %lu MHz, SSHIFT off\n", (unsigned long)(qspi_clock_hz(200000000u) / 1000000u));
    con_printf("JEDEC ID %02X %02X %02X: %s\n", in->jedec[0], in->jedec[1], in->jedec[2], w25_id_text(in->id));
    con_printf("SR1 %02X  SR2 %02X (QE=%u, SUS=%u)  SR3 %02X (drive %u %%)\n", in->sr1, in->sr2,
               (in->sr2 >> 1) & 1u, (in->sr2 >> 7) & 1u, in->sr3, w25_drv_percent(in->sr3));
    if (!in->busy_cleared) con_puts("  BUSY never cleared within 2 s\n");
    if (in->was_suspended) con_puts("  flash was in erase/program suspend: resumed\n");
    if (in->id == W25_ID_OK && !(in->sr2 & W25_SR2_QE)) con_puts("  QE = 0 on an -IQ ID: unexpected\n");
    if (in->id == W25_ID_OK && w25_drv_percent(in->sr3) != 25) con_puts("  drive is not the -IQ default 25 %\n");
}

static bool erase_sector(uint32_t addr)
{
    if (!qcmd(0x06)) return false;                       /* Write Enable */
    QUADSPI->CCR = ccr(0x20, M_SINGLE, M_SINGLE, M_NONE, 0, M_NONE, FMODE_WRITE);
    QUADSPI->AR = addr;                                  /* starts the command */
    if (!wait_done(1000)) return false;
    return wait_not_busy(1000);                          /* 45 ms typ, 400 ms max */
}

static bool program_page(uint8_t instr, uint32_t dmode, uint32_t addr, const uint8_t *buf)
{
    if (!qcmd(0x06)) return false;
    if (!qwrite(instr, addr, dmode, buf, 256)) return false;
    return wait_not_busy(10);                            /* 0.4 ms typ, 3 ms max */
}

static void report(const char *what, const uint8_t *exp, const uint8_t *got, size_t n, bool quad)
{
    size_t bad = count_mismatches(exp, got, n);
    if (!bad) { con_printf("  %-34s OK\n", what); return; }
    con_printf("  %-34s %u of %u bytes wrong", what, (unsigned)bad, (unsigned)n);
    if (quad) {
        uint8_t m = quad_io_error_mask(exp, got, n);
        con_printf(", errors on IO lines:%s%s%s%s", m & 1 ? " IO0(PC9)" : "", m & 2 ? " IO1(PC10)" : "",
                   m & 4 ? " IO2(PE2)" : "", m & 8 ? " IO3(PA1)" : "");
    }
    con_printf("; first: exp %02X got %02X\n", exp[0], got[0]);
}

bool qspi_test(void)
{
    /* No erase or program below the low-battery warning [IC_GUIDE §5 Firmware
     * rule 7]. Bring-up keeps it simple: only with USB present (VBUS_GD). */
    uint8_t r11;
    if (!bq_read(0x11, &r11) || !(r11 & BQ_R11_VBUS_GD)) {
        con_puts("refused: erase/program only with USB power present (charger VBUS_GD = 1) [IC_GUIDE §5 rule 7]\n");
        return false;
    }
    qspi_info_t info;
    if (!qspi_boot(&info)) {
        qspi_print_info(&info);
        con_puts("refused: ID or QE wrong; never erase on a bad ID [IC_GUIDE §5 Firmware rule 2]\n");
        return false;
    }
    static uint8_t a[256], b[256], got[256];
    con_printf("Test sector 0x%06lX (last 4 KB; its contents are lost):\n", (unsigned long)TEST_ADDR);
    if (!erase_sector(TEST_ADDR)) { con_puts("  sector erase (20h) timed out\n"); return false; }
    memset(a, 0xFF, sizeof a);
    qread(0x03, M_SINGLE, true, TEST_ADDR, M_SINGLE, M_SINGLE, 0, false, got, 256);
    report("erase -> read 03h (all FF)", a, got, 256, false);

    test_pattern(a, 256, 0x1234567u);
    test_pattern(b, 256, 0x89ABCDEu);
    bool ok = program_page(0x02, M_SINGLE, TEST_ADDR, a);                 /* 1-line program */
    ok = program_page(0x32, M_QUAD, TEST_ADDR + 0x100u, b) && ok;         /* Quad Page Program */
    if (!ok) con_puts("  a page program timed out\n");

    memset(got, 0, sizeof got);
    qread(0x03, M_SINGLE, true, TEST_ADDR, M_SINGLE, M_SINGLE, 0, false, got, 256);
    report("02h page -> read 03h (1-line)", a, got, 256, false);
    memset(got, 0, sizeof got);
    /* EBh: address on 4 lines, mode byte (2 clocks) + 4 dummy = 6 [IC_GUIDE §5 rule 3]. */
    qread(0xEB, M_SINGLE, true, TEST_ADDR, M_QUAD, M_QUAD, 4, true, got, 256);
    report("02h page -> read EBh (quad I/O)", a, got, 256, true);
    memset(got, 0, sizeof got);
    qread(0xEB, M_SINGLE, true, TEST_ADDR + 0x100u, M_QUAD, M_QUAD, 4, true, got, 256);
    report("32h quad page -> read EBh (quad I/O)", b, got, 256, true);
    memset(got, 0, sizeof got);
    qread(0x6B, M_SINGLE, true, TEST_ADDR + 0x100u, M_SINGLE, M_QUAD, 8, false, got, 256);
    report("32h quad page -> read 6Bh (quad out)", b, got, 256, true);
    return true;
}
