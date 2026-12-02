/*
 * clock.c — power supply, clock tree, USB clock, LSE and MPU for bring-up.
 *
 * Clock plan (400 MHz on every silicon revision, IC_GUIDE §1 Firmware rule 1):
 *   HSE 8 MHz (or HSI 64 MHz if the crystal doesn't start) → PLL1 ref 4 MHz
 *   → VCO 800 MHz → P /2 = 400 MHz SYSCLK, Q /10 = 80 MHz FMC kernel clock.
 *   HCLK 200 MHz (AXI, QUADSPI kernel), APB1–4 100 MHz (I²C1, USART1 kernels).
 *   USB 48 MHz from HSI48 trimmed by the CRS (no HSE needed for USB).
 */
#include "clock.h"
#include "rev_policy.h"
#include "tick.h"
#include "stm32h7xx.h"

clock_status_t g_clock;

#define BOOTLOADER_VERSION_ADDR 0x1FF1E7FEu   /* AN2606 Table 3, H74x/75x row */

static void set_field(volatile uint32_t *reg, uint32_t mask, uint32_t value)
{
    *reg = (*reg & ~mask) | (value & mask);
}

static void crs_start(enum crs_sync sync)
{
    RCC->APB1HENR |= RCC_APB1HENR_CRSEN;
    (void)RCC->APB1HENR;
    CRS->CR &= ~CRS_CR_CEN;
    CRS->CFGR = crs_cfgr_value(sync);
    CRS->CR |= CRS_CR_AUTOTRIMEN | CRS_CR_CEN;
    g_clock.crs_running = true;
    g_clock.crs_on_lse = (sync == CRS_SYNC_LSE);
}

void clock_init(void)
{
    tick_dwt_init();

    /* Silicon revision [IC_GUIDE §1 Firmware rule 1; RM0433 DBGMCU_IDC]. */
    uint32_t idc = DBGMCU->IDCODE;
    g_clock.rev_id = (uint16_t)(idc >> 16);
    g_clock.dev_id = (uint16_t)(idc & 0xFFFu);
    rev_policy_t pol = rev_policy(g_clock.rev_id);
    g_clock.rev_name = pol.name;
    g_clock.lsedrv = pol.lsedrv;
    g_clock.bootloader_version = *(volatile uint8_t *)BOOTLOADER_VERSION_ADDR;

    /* Supply: LDO only, this package has no SMPS [IC_GUIDE §1 Circuit, Parts
     * C7/C8 "LDO only"]. PWR_CR3 takes one write of LDOEN/BYPASS (SCUEN)
     * [RM0433 PWR_CR3]; then wait for ACTVOSRDY. */
    g_clock.pwr_cr3_before = PWR->CR3;
    PWR->CR3 = (PWR->CR3 & ~(PWR_CR3_SCUEN | PWR_CR3_LDOEN | PWR_CR3_BYPASS)) | PWR_CR3_LDOEN;
    g_clock.actvos_ok = wait_bits(&PWR->CSR1, PWR_CSR1_ACTVOSRDY, PWR_CSR1_ACTVOSRDY, 100000);

    /* VOS1 before raising the clock (RM0433 PWR_D3CR VOS: 11 = Scale 1).
     * VOS0 (480 MHz) is not used: rev Y has none [IC_GUIDE §1 Limits]. */
    set_field(&PWR->D3CR, PWR_D3CR_VOS, PWR_D3CR_VOS_0 | PWR_D3CR_VOS_1);
    (void)PWR->D3CR;
    g_clock.vos_ok = wait_bits(&PWR->D3CR, PWR_D3CR_VOSRDY, PWR_D3CR_VOSRDY, 100000);

    /* HSE: 2 ms typical start-up [IC_GUIDE §1 Timing]; allow 50 ms, then
     * fall back to HSI so the board still enumerates and can report it. */
    RCC->CR |= RCC_CR_HSEON;
    g_clock.hse_ok = wait_bits(&RCC->CR, RCC_CR_HSERDY, RCC_CR_HSERDY, 50000);
    uint32_t divm;
    if (g_clock.hse_ok) {
        divm = 2u;                                   /* 8 MHz / 2 = 4 MHz */
        set_field(&RCC->PLLCKSELR, RCC_PLLCKSELR_PLLSRC, RCC_PLLCKSELR_PLLSRC_HSE);
    } else {
        RCC->CR &= ~RCC_CR_HSEON;
        divm = 16u;                                  /* 64 MHz / 16 = 4 MHz */
        set_field(&RCC->PLLCKSELR, RCC_PLLCKSELR_PLLSRC, RCC_PLLCKSELR_PLLSRC_HSI);
    }
    set_field(&RCC->PLLCKSELR, RCC_PLLCKSELR_DIVM1, divm << RCC_PLLCKSELR_DIVM1_Pos);

    /* PLL1: input range 4–8 MHz (PLL1RGE = 10), wide VCO (192–836 MHz,
     * DS12110 PLL table), N = 200 → 800 MHz, P /2 = 400 MHz, Q /10 = 80 MHz
     * (the FMC kernel clock [IC_GUIDE §8 Firmware rule 1: "PLL1Q = 800 MHz
     * VCO / 10"]), R /2 (unused). */
    RCC->PLLCFGR = (RCC->PLLCFGR & ~(RCC_PLLCFGR_PLL1RGE | RCC_PLLCFGR_PLL1VCOSEL | RCC_PLLCFGR_PLL1FRACEN))
                 | (2u << RCC_PLLCFGR_PLL1RGE_Pos)
                 | RCC_PLLCFGR_DIVP1EN | RCC_PLLCFGR_DIVQ1EN | RCC_PLLCFGR_DIVR1EN;
    RCC->PLL1DIVR = ((200u - 1u) << RCC_PLL1DIVR_N1_Pos) | ((2u - 1u) << RCC_PLL1DIVR_P1_Pos)
                  | ((10u - 1u) << RCC_PLL1DIVR_Q1_Pos) | ((2u - 1u) << RCC_PLL1DIVR_R1_Pos);
    RCC->CR |= RCC_CR_PLL1ON;
    g_clock.pll_ok = wait_bits(&RCC->CR, RCC_CR_PLL1RDY, RCC_CR_PLL1RDY, 10000);

    if (g_clock.pll_ok && g_clock.vos_ok) {
        /* Flash: 200 MHz AXI at VOS1 → 2 wait states, WRHIGHFREQ = 10
         * [RM0433 Table 17]. Set before raising the clock, read back. */
        FLASH->ACR = (FLASH->ACR & ~(FLASH_ACR_LATENCY | FLASH_ACR_WRHIGHFREQ))
                   | FLASH_ACR_LATENCY_2WS | FLASH_ACR_WRHIGHFREQ_1;
        (void)FLASH->ACR;

        /* Bus dividers: CPU /1 = 400, HCLK /2 = 200, every APB /2 = 100 MHz. */
        RCC->D1CFGR = RCC_D1CFGR_D1CPRE_DIV1 | RCC_D1CFGR_HPRE_DIV2 | RCC_D1CFGR_D1PPRE_DIV2;
        RCC->D2CFGR = RCC_D2CFGR_D2PPRE1_DIV2 | RCC_D2CFGR_D2PPRE2_DIV2;
        RCC->D3CFGR = RCC_D3CFGR_D3PPRE_DIV2;

        set_field(&RCC->CFGR, RCC_CFGR_SW, RCC_CFGR_SW_PLL1);
        g_clock.sysclk_on_pll = wait_bits(&RCC->CFGR, RCC_CFGR_SWS, RCC_CFGR_SWS_PLL1, 10000);
    }
    g_cpu_hz = g_clock.sysclk_on_pll ? pol.sysclk_hz : 64000000u;
    g_clock.sysclk_hz = g_cpu_hz;
    SystemCoreClock = g_cpu_hz;          /* TinyUSB's dwc2 port reads it */
    tick_systick_init();

    /* FMC kernel clock from PLL1Q (FMCSEL = 01), not HCLK3: the panel needs
     * 10 ns data hold and the FMC gives one kernel clock + 0.5 ns
     * [IC_GUIDE §8 Gotchas, Firmware rule 1; RM0433 RCC_D1CCIPR].
     * QUADSPI stays on HCLK3 (200 MHz, QSPISEL = 00) and divides by 4. */
    set_field(&RCC->D1CCIPR, RCC_D1CCIPR_FMCSEL, RCC_D1CCIPR_FMCSEL_0);
    set_field(&RCC->D1CCIPR, RCC_D1CCIPR_QSPISEL, 0u);

    /* LSE: backup-domain access, drive strength per revision, then start it.
     * Don't block boot on it (2 s typical start) [IC_GUIDE §1 Timing]. Never
     * enable LSE CSS [IC_GUIDE §1 Firmware rule 2]: LSECSSON is left at 0. */
    PWR->CR1 |= PWR_CR1_DBP;
    wait_bits(&PWR->CR1, PWR_CR1_DBP, PWR_CR1_DBP, 1000);
    if (!(RCC->BDCR & RCC_BDCR_LSERDY)) {
        RCC->BDCR &= ~RCC_BDCR_LSEON;
        set_field(&RCC->BDCR, RCC_BDCR_LSEDRV, (uint32_t)pol.lsedrv << RCC_BDCR_LSEDRV_Pos);
        RCC->BDCR |= RCC_BDCR_LSEON;
    }
    g_clock.lsedrv_written = (uint8_t)((RCC->BDCR & RCC_BDCR_LSEDRV) >> RCC_BDCR_LSEDRV_Pos);
    g_clock.lse_wanted_for_crs = (pol.crs == CRS_SYNC_LSE);

    /* USB supply detector: PWR_CR3 USB33DEN, then USB33RDY
     * [IC_GUIDE §1 Gotchas "USB supply", Firmware rule 3; RM0433 §6.4.7]. */
    PWR->CR3 |= PWR_CR3_USB33DEN;
    g_clock.usb33rdy = wait_bits(&PWR->CR3, PWR_CR3_USB33RDY, PWR_CR3_USB33RDY, 10000);
    g_clock.pwr_cr3_after = PWR->CR3;

    /* USB kernel clock: HSI48 (USBSEL = 11) trimmed by the CRS
     * [IC_GUIDE §1 Firmware rule 3, §10 Firmware]. */
    RCC->CR |= RCC_CR_HSI48ON;
    g_clock.hsi48_ok = wait_bits(&RCC->CR, RCC_CR_HSI48RDY, RCC_CR_HSI48RDY, 10000);
    set_field(&RCC->D2CCIP2R, RCC_D2CCIP2R_USBSEL, RCC_D2CCIP2R_USBSEL_0 | RCC_D2CCIP2R_USBSEL_1);

    if (pol.crs == CRS_SYNC_USB_SOF)
        crs_start(CRS_SYNC_USB_SOF);
    /* else: the CRS starts on the LSE once LSERDY is set (clock_wait_lse_for_usb). */
}

bool clock_wait_lse_for_usb(uint32_t timeout_ms)
{
    /* Rev Y: the CRS must sync to the LSE (ES0392 2.2.3), and untrimmed HSI48
     * is only ±1 % [DS12110 Table 46] against USB full speed's ±0.25 %, so
     * wait for the LSE before connecting USB. Gives up after timeout_ms and
     * lets USB try anyway (reported in "info"). */
    if (!g_clock.lse_wanted_for_crs) return true;
    uint32_t start = millis();
    while (!(RCC->BDCR & RCC_BDCR_LSERDY)) {
        if ((uint32_t)(millis() - start) > timeout_ms) {
            g_clock.lse_wait_timed_out = true;
            return false;
        }
    }
    g_clock.lse_ready_ms = millis();
    g_clock.lse_ok = true;
    crs_start(CRS_SYNC_LSE);
    delay_us(5000);   /* a few CRS sync periods (≈ 1 ms each at 1024 Hz) */
    return true;
}

void clock_poll(void)
{
    if (!g_clock.lse_ok && (RCC->BDCR & RCC_BDCR_LSERDY)) {
        g_clock.lse_ok = true;
        if (!g_clock.lse_ready_ms) g_clock.lse_ready_ms = millis();
        if (g_clock.lse_wanted_for_crs && !g_clock.crs_running)
            crs_start(CRS_SYNC_LSE);
    }
}

void mpu_init(void)
{
    /* FMC bank 1 (0x6000 0000, 256 MB) as Device, shareable, execute-never:
     * otherwise the M7 treats it as Normal memory and may merge, reorder or
     * speculatively read (pulse RDX on) the display registers
     * [IC_GUIDE §1 Firmware rule 4, §8 Gotchas, §8 Firmware rule 3;
     * RM0433 Table 7]. ARMv7-M encoding: TEX 000, C 0, B 1 = shared Device. */
    __DMB();
    MPU->CTRL = 0;
    MPU->RNR  = 0;
    MPU->RBAR = 0x60000000u;
    MPU->RASR = MPU_RASR_XN_Msk
              | (3u << MPU_RASR_AP_Pos)          /* full access */
              | (0u << MPU_RASR_TEX_Pos)
              | MPU_RASR_S_Msk
              | MPU_RASR_B_Msk
              | (27u << MPU_RASR_SIZE_Pos)       /* 2^(27+1) = 256 MB */
              | MPU_RASR_ENABLE_Msk;
    MPU->CTRL = MPU_CTRL_PRIVDEFENA_Msk | MPU_CTRL_ENABLE_Msk;
    __DSB();
    __ISB();
}

uint32_t clock_crs_trim(void)
{
    return (CRS->CR & CRS_CR_TRIM) >> CRS_CR_TRIM_Pos;
}

uint32_t clock_crs_isr(void)
{
    return CRS->ISR;
}
