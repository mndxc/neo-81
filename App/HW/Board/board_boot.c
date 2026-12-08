/**
 * @file    board_boot.c
 * @brief   See board_boot.h. Each rule cites its IC_GUIDE §1 source.
 *
 * PC13 is not touched here or anywhere else: CubeMX sets it to analog
 * (checked by h743/check_pins.py) and nothing may toggle it, or the 32 kHz
 * crystal next to it drifts [IC_GUIDE §1 Firmware rule 2; ES0392 2.2.30].
 */

#include "board_boot.h"
#include "rev_policy.h"
#include "stm32h7xx_hal.h"
#include <string.h>

/* Linker symbols for the .dtcm section (STM32H743VG_neo81.ld). */
extern uint8_t __dtcm_start__[], __dtcm_end__[];

/*---------------------------------------------------------------------------
 * The jump to the ROM bootloader [IC_GUIDE §1 Gotchas "USB DFU": "a
 * firmware jump to 0x1FF09800 (the app's stack pointer must be below RAM
 * end − 16 bytes)"; AN2606 Table 3].
 *
 * Board_RestartToDfu leaves a word in .noinit (DTCM: not cached, kept
 * through a system reset) and resets; the next boot jumps before anything
 * runs. "Before anything" matters: CubeMX's ExitRun0Mode, which the
 * startup code calls first, writes the supply configuration in PWR_CR3,
 * which takes one write per power-on, and the bootloader needs that write
 * unused. The link wraps ExitRun0Mode (-Wl,--wrap, root CMakeLists.txt),
 * so the check comes first without editing CubeMX's files.
 *--------------------------------------------------------------------------*/

#define SYSMEM_BASE       0x1FF09800u
#define DFU_REQUEST_MAGIC 0xDF00B007u

static volatile uint32_t s_dfu_request __attribute__((section(".noinit")));

void __real_ExitRun0Mode(void);
void __wrap_ExitRun0Mode(void);

void __wrap_ExitRun0Mode(void)
{
    if (s_dfu_request == DFU_REQUEST_MAGIC) {
        /* Straight after a software reset: every peripheral and clock is at
         * its reset value, PD12 (backlight) and PB0 (PI_EN) are analog, held
         * off by their pull-downs [§4 Firmware rule 6, §6 Firmware rule 5]. */
        s_dfu_request = 0;
        uint32_t sp   = *(volatile uint32_t *)SYSMEM_BASE;
        uint32_t pc   = *(volatile uint32_t *)(SYSMEM_BASE + 4u);
        /* One statement: unoptimised code would read pc from the old stack
         * after the switch. */
        __asm volatile("msr msp, %0\n\tbx %1" : : "r"(sp), "r"(pc) : "memory");
        __builtin_unreachable();
    }
    __real_ExitRun0Mode();
}

void Board_RestartToDfu(void)
{
    __disable_irq();
    s_dfu_request = DFU_REQUEST_MAGIC;
    __DSB();
    NVIC_SystemReset();
}

static uint16_t     s_rev_id;
static rev_policy_t s_policy;
static int          s_crs_started;

void Board_EarlyInit(void)
{
    /* The D2 SRAMs hold the LVGL heap and the display frame (.ram_d2):
     * their clocks are off after reset [RM0433 RCC_AHB2ENR]. */
    __HAL_RCC_D2SRAM1_CLK_ENABLE();
    __HAL_RCC_D2SRAM2_CLK_ENABLE();
    __HAL_RCC_D2SRAM3_CLK_ENABLE();
    /* .dtcm is NOLOAD so the startup code skips it; C still expects zero. */
    memset(__dtcm_start__, 0, (size_t)(__dtcm_end__ - __dtcm_start__));
}

static void crs_start(enum crs_sync sync)
{
    __HAL_RCC_CRS_CLK_ENABLE();
    CRS->CR &= ~CRS_CR_CEN;
    CRS->CFGR = crs_cfgr_value(sync);
    CRS->CR |= CRS_CR_AUTOTRIMEN | CRS_CR_CEN;
    s_crs_started = 1;
}

/* ES0392 2.7.4 "QUADSPI internal timing criticality", ST's sequence as
 * given, after every reset and before QUADSPI is configured (MX_QUADSPI_Init
 * runs after Board_Init). The second CR write must land < 127 kernel clocks
 * after the first CCR write: interrupts masked [IC_GUIDE §5 Firmware rule 1]. */
static void qspi_errata_2_7_4(void)
{
    __HAL_RCC_QSPI_CLK_ENABLE();
    __disable_irq();
    QUADSPI->CR = 0;
    while (QUADSPI->SR & QUADSPI_SR_BUSY) {
    }
    QUADSPI->CR  = 0xFF000001u;
    QUADSPI->CCR = 0x20000000u;
    QUADSPI->CCR = 0x20000000u;
    QUADSPI->CR  = 0;
    while (QUADSPI->SR & QUADSPI_SR_BUSY) {
    }
    __enable_irq();
}

void Board_Init(void)
{
    qspi_errata_2_7_4();

    /* D-cache on. Safe because nothing here uses DMA: the display, the
     * QUADSPI flash and the I2C charger are all driven by the CPU. The FMC
     * window is Device memory in the MPU (MPU_Config, region 1), so display
     * writes are never cached, merged or reordered [IC_GUIDE §1 Firmware
     * rule 4]. A driver that adds DMA must clean/invalidate its buffers. */
    SCB_EnableDCache();

    /* The cycle counter, for Board_DelayUs. The M7's DWT is locked until
     * its key is written. */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->LAR    = 0xC5ACCE55u;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    /* Silicon revision [IC_GUIDE §1 Firmware rule 1]. SystemClock_Config
     * already runs at 400 MHz on every revision (no VOS0). */
    s_rev_id = (uint16_t)(DBGMCU->IDCODE >> 16);
    s_policy = rev_policy(s_rev_id);

    /* LSE: drive level per revision, then start it without waiting: it
     * takes about 2 s [IC_GUIDE §1 Timing]. LSEDRV is written raw from the
     * policy; HAL's __HAL_RCC_LSEDRIVE_CONFIG swaps the bits for rev Y
     * itself, so the two must not be combined. LSE CSS stays off [rule 2]. */
    HAL_PWR_EnableBkUpAccess();
    if (!(RCC->BDCR & RCC_BDCR_LSERDY)) {
        RCC->BDCR &= ~RCC_BDCR_LSEON;
        MODIFY_REG(RCC->BDCR, RCC_BDCR_LSEDRV, (uint32_t)s_policy.lsedrv << RCC_BDCR_LSEDRV_Pos);
        RCC->BDCR |= RCC_BDCR_LSEON;
    }

    /* CRS trims HSI48 for USB: to USB SOF, except on rev Y, where it must
     * use the LSE (ES0392 2.2.3), which starts it from Board_Poll(). */
    if (s_policy.crs == CRS_SYNC_USB_SOF) crs_start(CRS_SYNC_USB_SOF);
}

void Board_Poll(void)
{
    if (!s_crs_started && s_policy.crs == CRS_SYNC_LSE && (RCC->BDCR & RCC_BDCR_LSERDY))
        crs_start(CRS_SYNC_LSE);
}

uint16_t Board_RevId(void)
{
    return s_rev_id;
}

void Board_DelayUs(uint32_t us)
{
    uint32_t start  = DWT->CYCCNT;
    uint32_t cycles = us * (SystemCoreClock / 1000000u);
    while ((uint32_t)(DWT->CYCCNT - start) < cycles) {
    }
}
