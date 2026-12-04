/**
 * @file    board_irq.h
 * @brief   The interrupt lines that more than one driver shares.
 *
 * EXTI5 (PB5, the charger's INT, falling edge) and EXTI6 (PD6, the panel's
 * TE, rising edge) share one vector, EXTI9_5. CubeMX sets the pins and
 * their edges (main.c MX_GPIO_Init) but not the NVIC; this does that and
 * hands each line to its driver. The panel keeps EXTI6 masked except
 * while it waits for a TE pulse (lcd.c) [IC_GUIDE §8 Firmware rule 4].
 */

#ifndef BOARD_IRQ_H
#define BOARD_IRQ_H

/* Below configMAX_SYSCALL_INTERRUPT_PRIORITY (5): the handlers wake tasks
 * through CMSIS-RTOS calls. */
#define BOARD_IRQ_PRIORITY 6u

/** From a task, after Charger_Init and Lcd_Init: EXTI9_5 on. */
void Board_IrqInit(void);

#endif /* BOARD_IRQ_H */
