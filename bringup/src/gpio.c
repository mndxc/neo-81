/* gpio.c — register-level GPIO helpers and the boot-time pin states. */
#include "gpio.h"

void gpio_clocks_on(void)
{
    RCC->AHB4ENR |= RCC_AHB4ENR_GPIOAEN | RCC_AHB4ENR_GPIOBEN | RCC_AHB4ENR_GPIOCEN |
                    RCC_AHB4ENR_GPIODEN | RCC_AHB4ENR_GPIOEEN | RCC_AHB4ENR_GPIOHEN;
    (void)RCC->AHB4ENR;   /* read back: the clock is on before the first access */
}

void gpio_config(pin_t p, unsigned mode, unsigned otype, unsigned pull, unsigned speed)
{
    GPIO_TypeDef *g = p.port;
    unsigned n = p.pin;
    g->OTYPER  = (g->OTYPER  & ~(1u << n))       | ((otype & 1u) << n);
    g->OSPEEDR = (g->OSPEEDR & ~(3u << (2 * n))) | ((speed & 3u) << (2 * n));
    g->PUPDR   = (g->PUPDR   & ~(3u << (2 * n))) | ((pull & 3u) << (2 * n));
    g->MODER   = (g->MODER   & ~(3u << (2 * n))) | ((mode & 3u) << (2 * n));
}

void gpio_af(pin_t p, unsigned af, unsigned otype, unsigned pull, unsigned speed)
{
    GPIO_TypeDef *g = p.port;
    unsigned n = p.pin;
    volatile uint32_t *afr = &g->AFR[n >> 3];
    unsigned sh = (n & 7u) * 4u;
    *afr = (*afr & ~(0xFu << sh)) | ((af & 0xFu) << sh);
    gpio_config(p, GPIO_AF, otype, pull, speed);
}

void gpio_output(pin_t p, bool level, unsigned otype, unsigned speed)
{
    gpio_write(p, level);
    gpio_config(p, GPIO_OUT, otype, GPIO_NOPULL, speed);
}

void gpio_analog_mask(GPIO_TypeDef *port, uint32_t mask)
{
    for (unsigned n = 0; n < 16; n++) {
        if (mask & (1u << n)) {
            port->PUPDR &= ~(3u << (2 * n));
            port->MODER |= (3u << (2 * n));
        }
    }
}

void gpio_af_mask(GPIO_TypeDef *port, uint32_t mask, unsigned af, unsigned speed)
{
    for (unsigned n = 0; n < 16; n++)
        if (mask & (1u << n))
            gpio_af((pin_t){ port, (uint8_t)n }, af, GPIO_PP, GPIO_NOPULL, speed);
}

void board_pins_init(void)
{
    gpio_clocks_on();

    /* Charger OTG (boost enable): drive LOW and keep it there. The BQ25895's
     * boost is not used on this board; R7 also pulls it down
     * [IC_GUIDE §2 Firmware rules 5 and 9, §4 Firmware rule 8]. */
    gpio_output(PIN_BQ_OTG, false, GPIO_PP, GPIO_SPEED_LOW);

    /* Pi enable: read as an input, never driven by the bring-up firmware.
     * R14 holds U8 off; the Pi stays off until the J5 load checks pass
     * [IC_GUIDE §4 Firmware rules 1 and 9]. */
    gpio_config(PIN_PI_EN, GPIO_IN, GPIO_PP, GPIO_NOPULL, GPIO_SPEED_LOW);

    /* Pi UART: analog while PI_EN is low [IC_GUIDE §4 Firmware rule 4]. */
    gpio_config(PIN_PI_TX, GPIO_ANALOG, GPIO_PP, GPIO_NOPULL, GPIO_SPEED_LOW);
    gpio_config(PIN_PI_RX, GPIO_ANALOG, GPIO_PP, GPIO_NOPULL, GPIO_SPEED_LOW);

    /* ON key: input with the internal pull-up, never an output
     * [IC_GUIDE §9 Firmware rule 1]. */
    gpio_config(PIN_KEY_POWER, GPIO_IN, GPIO_PP, GPIO_PULLUP, GPIO_SPEED_LOW);

    /* Charger INT: open drain with R6 to +3V3; plain input. */
    gpio_config(PIN_BQ_INT, GPIO_IN, GPIO_PP, GPIO_NOPULL, GPIO_SPEED_LOW);

    /* Panel TE: input with pull-down, so an unplugged FFC doesn't float
     * [IC_GUIDE §8 Gotchas "TE is an output that can float", Firmware rule 4]. */
    gpio_config(PIN_LCD_TE, GPIO_IN, GPIO_PP, GPIO_PULLDOWN, GPIO_SPEED_LOW);

    /* PD12 (backlight EN) stays analog until the backlight is first used; the
     * AW9364's internal pull-down keeps it off [IC_GUIDE §6 Firmware, first
     * paragraph]. PD13 (RESX) stays analog until "lcd": carrier R1 holds it high.
     * Analog inputs: CC sense, battery sense. */
    gpio_config(PIN_BL_EN, GPIO_ANALOG, GPIO_PP, GPIO_NOPULL, GPIO_SPEED_LOW);
    gpio_config(PIN_CC1_ADC, GPIO_ANALOG, GPIO_PP, GPIO_NOPULL, GPIO_SPEED_LOW);
    gpio_config(PIN_CC2_ADC, GPIO_ANALOG, GPIO_PP, GPIO_NOPULL, GPIO_SPEED_LOW);
    gpio_config(PIN_VBAT_SENSE, GPIO_ANALOG, GPIO_PP, GPIO_NOPULL, GPIO_SPEED_LOW);

    /* Every unused pin in analog mode, no pull: PC13 never toggles (ES0392
     * 2.2.30, it disturbs the LSE), PB15 is never pulled low (the ROM
     * bootloader then won't connect) [IC_GUIDE §1 Firmware rules 2 and 7;
     * PIN_PLAN "Spare GPIO"; ROADMAP "Unused pins"]. PA15/PB4 leave their
     * JTAG reset state (SWD on PA13/PA14 and SWO on PB3 are untouched). */
    gpio_analog_mask(GPIOA, UNUSED_PORTA);
    gpio_analog_mask(GPIOB, UNUSED_PORTB);
    gpio_analog_mask(GPIOC, UNUSED_PORTC);
    gpio_analog_mask(GPIOD, UNUSED_PORTD);
}
