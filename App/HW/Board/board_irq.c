/**
 * @file    board_irq.c
 * @brief   See board_irq.h.
 */

#include "board_irq.h"
#include "charger.h"
#include "lcd.h"
#include "main.h"

/* GPIO_PIN_n is 1 << n, as is EXTI line n's bit. */
#define LINES (CHG_INT_Pin | LCD_TE_Pin)

void EXTI9_5_IRQHandler(void)
{
    uint32_t pr  = EXTI_D1->PR1 & LINES;
    EXTI_D1->PR1 = pr;
    if (pr & CHG_INT_Pin) Charger_IntFromIsr();
    if (pr & LCD_TE_Pin) Lcd_TeFromIsr();
}

void Board_IrqInit(void)
{
    HAL_NVIC_SetPriority(EXTI9_5_IRQn, BOARD_IRQ_PRIORITY, 0);
    HAL_NVIC_EnableIRQ(EXTI9_5_IRQn);
}
