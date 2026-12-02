/* tick.h — 1 ms SysTick time base and DWT cycle-counter delays. */
#ifndef TICK_H
#define TICK_H

#include <stdint.h>
#include <stdbool.h>

extern volatile uint32_t g_cpu_hz;

void tick_dwt_init(void);              /* cycle counter on; usable before SysTick */
void tick_systick_init(void);          /* 1 kHz SysTick from g_cpu_hz */
uint32_t millis(void);
uint32_t cycles(void);
void delay_us(uint32_t us);            /* busy wait, no USB service: keep short */
void delay_ms(uint32_t ms);            /* services USB/console while waiting */

/* Wait for (reg & mask) == want, at most timeout_us. Returns true on success. */
bool wait_bits(volatile uint32_t *reg, uint32_t mask, uint32_t want, uint32_t timeout_us);

/* Called by delay_ms() while it waits; set by main (USB + console service). */
extern void (*g_idle_hook)(void);

#endif
