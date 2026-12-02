/* gpio.h — small register-level GPIO helpers (no HAL). */
#ifndef GPIO_H
#define GPIO_H

#include <stdbool.h>
#include "board.h"

enum { GPIO_IN = 0, GPIO_OUT = 1, GPIO_AF = 2, GPIO_ANALOG = 3 };
enum { GPIO_PP = 0, GPIO_OD = 1 };
enum { GPIO_NOPULL = 0, GPIO_PULLUP = 1, GPIO_PULLDOWN = 2 };
enum { GPIO_SPEED_LOW = 0, GPIO_SPEED_MEDIUM = 1, GPIO_SPEED_HIGH = 2, GPIO_SPEED_VHIGH = 3 };

void gpio_clocks_on(void);
void gpio_config(pin_t p, unsigned mode, unsigned otype, unsigned pull, unsigned speed);
void gpio_af(pin_t p, unsigned af, unsigned otype, unsigned pull, unsigned speed);
void gpio_analog_mask(GPIO_TypeDef *port, uint32_t mask);
void gpio_af_mask(GPIO_TypeDef *port, uint32_t mask, unsigned af, unsigned speed);

static inline void gpio_write(pin_t p, bool high) {
    p.port->BSRR = high ? (1u << p.pin) : (1u << (p.pin + 16));
}
static inline bool gpio_read(pin_t p) { return (p.port->IDR >> p.pin) & 1u; }
static inline bool gpio_out_level(pin_t p) { return (p.port->ODR >> p.pin) & 1u; }

/* Set the output level first, then switch the pin to output: no glitch. */
void gpio_output(pin_t p, bool level, unsigned otype, unsigned speed);

/* Boot-time pin states that hold for the whole bring-up session. */
void board_pins_init(void);

#endif
