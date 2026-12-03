/* tick.c — time base. */
#include "tick.h"
#include "stm32h7xx.h"

volatile uint32_t g_cpu_hz = 64000000u;   /* HSI after reset (RM0433 RCC) */
static volatile uint32_t s_ms;
void (*g_idle_hook)(void);

void SysTick_Handler(void) { s_ms++; }

void tick_dwt_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->LAR = 0xC5ACCE55u;               /* Cortex-M7: unlock DWT */
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

void tick_systick_init(void)
{
    SysTick_Config(g_cpu_hz / 1000u);
}

uint32_t millis(void) { return s_ms; }
uint32_t cycles(void) { return DWT->CYCCNT; }

void delay_us(uint32_t us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t n = us * (g_cpu_hz / 1000000u);
    while ((uint32_t)(DWT->CYCCNT - start) < n) { }
}

void delay_ms(uint32_t ms)
{
    uint32_t start = s_ms;
    while ((uint32_t)(s_ms - start) < ms) {
        if (g_idle_hook) g_idle_hook();
    }
}

bool wait_bits(volatile uint32_t *reg, uint32_t mask, uint32_t want, uint32_t timeout_us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t n = timeout_us * (g_cpu_hz / 1000000u);
    for (;;) {
        if ((*reg & mask) == want) return true;
        /* One last read after the timeout: the register is volatile and may
         * have changed since the check above. */
        // cppcheck-suppress identicalConditionAfterEarlyExit
        if ((uint32_t)(DWT->CYCCNT - start) >= n) return ((*reg & mask) == want);
    }
}
