/**
 * @file    backlight.c
 * @brief   See backlight.h. PD12 glue for backlight_seq.c.
 *
 * PD12 is a push-pull output, low speed, no pull, driven low from reset by
 * MX_GPIO_Init (the .ioc), so the chip starts shut down. Delays use
 * Board_DelayUs (the DWT cycle counter); each pin write is read back so the delay starts when the
 * pin has moved [IC_GUIDE §6 Firmware rule 1]. Only each 2 µs low is inside
 * a critical section [§6 Gotchas "An interrupt inside a low phase"].
 */

#include "backlight.h"
#include "backlight_seq.h"
#include "board_boot.h"
#include "main.h"

static int  s_level = BL_LEVELS - 1;
static bool s_lit;

static void hw_pin(void *ctx, bool high)
{
    (void)ctx;
    HAL_GPIO_WritePin(BL_EN_GPIO_Port, BL_EN_Pin, high ? GPIO_PIN_SET : GPIO_PIN_RESET);
    GPIO_PinState want = high ? GPIO_PIN_SET : GPIO_PIN_RESET;
    for (int i = 0; i < 1000 && HAL_GPIO_ReadPin(BL_EN_GPIO_Port, BL_EN_Pin) != want; i++) {
    }
}

static void hw_delay(void *ctx, uint32_t us)
{
    (void)ctx;
    Board_DelayUs(us);
}

static void hw_irq_off(void *ctx)
{
    (void)ctx;
    __disable_irq();
}

static void hw_irq_on(void *ctx)
{
    (void)ctx;
    __enable_irq();
}

static const bl_io_t s_io = {hw_pin, hw_delay, hw_irq_off, hw_irq_on, NULL};

void Backlight_On(void)
{
    bl_set_from_off(&s_io, bl_level_edges(s_level));
    s_lit = true;
}

void Backlight_Off(void)
{
    bl_off(&s_io);
    s_lit = false;
}

void Backlight_SetLevel(int level)
{
    if (level < 0) level = 0;
    if (level >= BL_LEVELS) level = BL_LEVELS - 1;
    s_level = level;
    if (s_lit) Backlight_On();
}
