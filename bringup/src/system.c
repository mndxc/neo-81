/* system.c — SystemInit (called by the startup code before .data/.bss are
 * set up) and the "enter ROM DFU" path. */
#include <stdint.h>
#include "stm32h7xx.h"

uint32_t SystemCoreClock = 64000000u;
uint32_t SystemD2Clock = 64000000u;

#define DFU_REQUEST_MAGIC 0xDF00B007u
/* ROM system memory, H74x/75x: bootloader entry 0x1FF09800
 * [IC_GUIDE §1 Gotchas "USB DFU": "a firmware jump to 0x1FF09800"]. */
#define SYSMEM_BASE 0x1FF09800u

__attribute__((section(".noinit"))) volatile uint32_t g_dfu_request;

/* Called by ST's startup code before SystemInit. Deliberately empty here:
 * PWR_CR3 takes one write of the supply bits (SCUEN, RM0433 PWR_CR3), and
 * the "dfu" path must reach the ROM bootloader with that write unused. The
 * LDO is on from reset on this package (no SMPS); clock_init() makes the one
 * write and waits for ACTVOSRDY [IC_GUIDE §1 Circuit "LDO only"]. */
void ExitRun0Mode(void) { }

void SystemInit(void)
{
    /* FPU: CP10/CP11 full access, before any floating-point instruction. */
    SCB->CPACR |= (0xFu << 20);
    __DSB();
    __ISB();

    if (g_dfu_request == DFU_REQUEST_MAGIC) {
        /* Straight after a software reset: every peripheral and clock is at
         * its reset value, PWR_CR3 hasn't been written, PD12 is analog (the
         * AW9364 pull-down keeps the backlight off) and PB0 is analog (R14
         * keeps the Pi off) [IC_GUIDE §4 Firmware rule 6, §6 Firmware rule 5].
         * The stack pointer we pass on comes from the ROM's own vector. */
        g_dfu_request = 0;
        uint32_t sp = *(volatile uint32_t *)SYSMEM_BASE;
        uint32_t pc = *(volatile uint32_t *)(SYSMEM_BASE + 4u);
        __set_MSP(sp);
        ((void (*)(void))pc)();
        for (;;) { }
    }
    SCB->VTOR = 0x08000000u;
}

void system_request_dfu(void)
{
    g_dfu_request = DFU_REQUEST_MAGIC;
    __DSB();
    NVIC_SystemReset();
}
