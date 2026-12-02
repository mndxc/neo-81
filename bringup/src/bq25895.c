/* bq25895.c — BQ25895 over I²C1 (PB8 SCL / PB9 SDA, AF4, 100 kHz).
 * Program 2 of the bring-up list: register dump, the start-up rules and a
 * charge-off switch for a bench supply on J3. */
#include <string.h>
#include "bq25895.h"
#include "i2c_timing.h"
#include "board.h"
#include "gpio.h"
#include "tick.h"
#include "console.h"

static bool s_bus_ok;
static bool s_have_snapshot;
static bool s_rules_ok;
static uint8_t s_boot_regs[BQ_NREGS];

#define I2C_TIMEOUT_US 5000u

bool bq_init_bus(void)
{
    RCC->APB1LENR |= RCC_APB1LENR_I2C1EN;
    (void)RCC->APB1LENR;
    /* Open drain, no internal pull: R8/R9 10 k to +3V3 [IC_GUIDE §2 Circuit]. */
    gpio_af(PIN_I2C1_SCL, 4, GPIO_OD, GPIO_NOPULL, GPIO_SPEED_LOW);
    gpio_af(PIN_I2C1_SDA, 4, GPIO_OD, GPIO_NOPULL, GPIO_SPEED_LOW);
    I2C1->CR1 = 0;
    I2C1->TIMINGR = I2C1_TIMINGR;       /* 100 kHz [IC_GUIDE §2 Timing "I²C"] */
    I2C1->CR1 = I2C_CR1_PE;
    s_bus_ok = true;
    return true;
}

static void i2c_recover(void)
{
    I2C1->CR1 &= ~I2C_CR1_PE;           /* software reset of the I²C state machine */
    (void)I2C1->CR1;
    I2C1->CR1 |= I2C_CR1_PE;
}

static bool i2c_wait(uint32_t flag)
{
    uint32_t start = cycles();
    uint32_t lim = I2C_TIMEOUT_US * (g_cpu_hz / 1000000u);
    for (;;) {
        uint32_t isr = I2C1->ISR;
        if (isr & I2C_ISR_NACKF) { I2C1->ICR = I2C_ICR_NACKCF | I2C_ICR_STOPCF; return false; }
        if (isr & flag) return true;
        if ((uint32_t)(cycles() - start) > lim) return false;
    }
}

bool bq_read(uint8_t reg, uint8_t *val)
{
    if (!s_bus_ok) bq_init_bus();
    I2C1->ICR = 0x3F38u;
    /* Write the register address, no STOP (AUTOEND = 0) ... */
    I2C1->CR2 = ((uint32_t)BQ25895_I2C_ADDR << 1) | (1u << I2C_CR2_NBYTES_Pos) | I2C_CR2_START;
    if (!i2c_wait(I2C_ISR_TXIS)) goto fail;
    I2C1->TXDR = reg;
    if (!i2c_wait(I2C_ISR_TC)) goto fail;
    /* ... then a repeated START to read one byte, AUTOEND. */
    I2C1->CR2 = ((uint32_t)BQ25895_I2C_ADDR << 1) | I2C_CR2_RD_WRN | (1u << I2C_CR2_NBYTES_Pos) |
                I2C_CR2_AUTOEND | I2C_CR2_START;
    if (!i2c_wait(I2C_ISR_RXNE)) goto fail;
    *val = (uint8_t)I2C1->RXDR;
    if (!i2c_wait(I2C_ISR_STOPF)) goto fail;
    I2C1->ICR = I2C_ICR_STOPCF;
    return true;
fail:
    i2c_recover();
    return false;
}

bool bq_write(uint8_t reg, uint8_t val)
{
    if (!s_bus_ok) bq_init_bus();
    I2C1->ICR = 0x3F38u;
    I2C1->CR2 = ((uint32_t)BQ25895_I2C_ADDR << 1) | (2u << I2C_CR2_NBYTES_Pos) | I2C_CR2_AUTOEND | I2C_CR2_START;
    if (!i2c_wait(I2C_ISR_TXIS)) goto fail;
    I2C1->TXDR = reg;
    if (!i2c_wait(I2C_ISR_TXIS)) goto fail;
    I2C1->TXDR = val;
    if (!i2c_wait(I2C_ISR_STOPF)) goto fail;
    I2C1->ICR = I2C_ICR_STOPCF;
    return true;
fail:
    i2c_recover();
    return false;
}

bool bq_read_all(uint8_t regs[BQ_NREGS])
{
    /* One register at a time: REG0C (faults) must not be part of a
     * multi-read [SLUSC88C §8.2.16.7], and 21 reads take ≈ 2 ms at 100 kHz. */
    for (uint8_t r = 0; r < BQ_NREGS; r++)
        if (!bq_read(r, &regs[r])) return false;
    return true;
}

static bool rmw(uint8_t reg, uint8_t (*f)(uint8_t), uint8_t *after)
{
    uint8_t v;
    if (!bq_read(reg, &v)) return false;
    if (!bq_write(reg, f(v))) return false;
    return bq_read(reg, after);
}

static uint8_t ichg_bringup(uint8_t r04) { return bq_r04_ichg(r04, BQ_ICHG_BRINGUP_CODE); }

bool bq_apply_rules(void)
{
    /* In this order, before anything else on I²C1 [IC_GUIDE §2 Firmware]:
     * 1. ICHG first: 512 mA ("start at 500 mA"; the register steps are 64 mA).
     * 2. Watchdog off (REG07 WATCHDOG = 00): a timeout would restore the
     *    2.048 A default charge current.
     * 3. Detection off: clear AUTO_DPDM_EN, HVDCP_EN, MAXC_EN, ICO_EN.
     * Rule 4 (input limit from the CC reading) is not done here: bring-up
     * leaves IINLIM at the charger's own 500 mA power-up value, the same as
     * the board before firmware runs [IC_GUIDE §10 Safety, "Drawing more
     * than Default allows"]. Rule 5/9 (PB7 low) is in board_pins_init(). */
    uint8_t r04, r07, r02;
    s_rules_ok = rmw(0x04, ichg_bringup, &r04) &&
                 rmw(0x07, bq_r07_watchdog_off, &r07) &&
                 rmw(0x02, bq_r02_detection_off, &r02);
    if (!s_rules_ok) return false;
    s_rules_ok = (bq_ichg_ma(r04) == 512u) && (bq_watchdog_s(r07) == 0u) &&
                 !(r02 & (BQ_R02_AUTO_DPDM_EN | BQ_R02_HVDCP_EN | BQ_R02_MAXC_EN | BQ_R02_ICO_EN));
    return s_rules_ok;
}

bool bq_boot(void)
{
    bq_init_bus();
    s_have_snapshot = bq_read_all(s_boot_regs);
    if (!s_have_snapshot) {
        con_puts("charger: no answer at I2C 0x6A (check U2, R8/R9, PB8/PB9)\n");
        return false;
    }
    bool ok = bq_apply_rules();
    con_printf("charger: %s, rules 1-3 %s (ICHG 512 mA, watchdog off, D+/D- detection off)\n",
               bq_is_bq25895(s_boot_regs[0x14]) ? "BQ25895 found" : "answers but PN is not BQ25895",
               ok ? "applied" : "FAILED");
    return ok;
}

static void print_regs(const uint8_t *regs)
{
    char line[160];
    for (uint8_t r = 0; r < BQ_NREGS; r++) {
        bq_describe(r, regs[r], line, sizeof line);
        con_printf("  REG%02X = 0x%02X  %s\n", r, regs[r], line);
    }
}

void bq_print_boot_snapshot(void)
{
    if (!s_have_snapshot) { con_puts("no boot snapshot (charger didn't answer at boot)\n"); return; }
    con_puts("Charger registers at boot, before the firmware changed anything:\n");
    print_regs(s_boot_regs);
}

void bq_print_dump(void)
{
    uint8_t regs[BQ_NREGS];
    if (!bq_read_all(regs)) { con_puts("charger: I2C read failed\n"); return; }
    /* REG0C twice: the first read returns the latched fault, the second the
     * present state [IC_GUIDE §2 Firmware rule 6]. regs[0x0C] is the first. */
    uint8_t r0c_now = 0;
    bool second = bq_read(0x0C, &r0c_now);
    con_puts("Charger registers now:\n");
    print_regs(regs);
    if (second) con_printf("  REG0C again = 0x%02X (present state; the line above is the latched fault)\n", r0c_now);
    if (regs[0x0C] & BQ_R0C_WATCHDOG_FAULT)
        con_puts("  WATCHDOG_FAULT seen: re-running rules 1-3 [IC_GUIDE §2 Firmware rule 2]\n"), bq_apply_rules();
    con_printf("  USB present (VBUS_GD) = %u; ADC fields (REG0E-REG12) are stale until \"bq adc\"\n",
               (regs[0x11] >> 7) & 1u);
}

bool bq_set_charging(bool enable)
{
    uint8_t v, after;
    if (!bq_read(0x03, &v)) return false;
    if (!bq_write(0x03, bq_r03_charge(v, enable))) return false;
    if (!bq_read(0x03, &after)) return false;
    return ((after & BQ_R03_CHG_CONFIG) != 0) == enable;
}

bool bq_adc_oneshot(void)
{
    /* One-shot conversion (CONV_RATE = 0, CONV_START = 1), up to 1 s
     * [IC_GUIDE §2 Firmware rule 8, Timing "ADC conversion"]. */
    uint8_t r02;
    if (!bq_read(0x02, &r02)) return false;
    if (!bq_write(0x02, (uint8_t)((r02 & ~BQ_R02_CONV_RATE) | BQ_R02_CONV_START))) return false;
    uint32_t start = millis();
    do {
        delay_ms(20);
        if (!bq_read(0x02, &r02)) return false;
    } while ((r02 & BQ_R02_CONV_START) && (uint32_t)(millis() - start) < 1500u);
    uint8_t r[5];
    for (int i = 0; i < 5; i++) if (!bq_read((uint8_t)(0x0E + i), &r[i])) return false;
    uint32_t ts = bq_tspct_x1000(r[2]);
    con_printf("ADC: VBAT %lu mV, VSYS %lu mV, VBUS %lu mV (VBUS_GD %u), ICHG %lu mA, TS %lu.%02lu %% of REGN%s\n",
               (unsigned long)bq_batv_mv(r[0]), (unsigned long)bq_sysv_mv(r[1]), (unsigned long)bq_vbusv_mv(r[3]),
               (r[3] >> 7) & 1u, (unsigned long)bq_ichgr_ma(r[4]), (unsigned long)(ts / 1000u),
               (unsigned long)((ts % 1000u) / 10u), (r02 & BQ_R02_CONV_START) ? " (conversion still running!)" : "");
    return true;
}

void bq_print_brief(void)
{
    uint8_t r0b, r11;
    if (!bq_read(0x0B, &r0b) || !bq_read(0x11, &r11)) { con_puts("  charger    : no answer on I2C1\n"); return; }
    con_printf("  charger    : %s, %s, VBUS_GD %u, rules 1-3 %s\n", bq_vbus_stat(r0b), bq_chrg_stat(r0b),
               (r11 >> 7) & 1u, s_rules_ok ? "applied" : "NOT applied");
}
