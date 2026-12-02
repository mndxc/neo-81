/* backlight.c — PD12 glue for backlight_seq: push-pull, low speed, no pull
 * [IC_GUIDE §6 Firmware, first paragraph]. Delays from the DWT cycle counter;
 * every BSRR write is read back so the delay starts when the pin has moved
 * [IC_GUIDE §6 Firmware rule 1]. */
#include "backlight.h"
#include "backlight_seq.h"
#include "board.h"
#include "gpio.h"
#include "tick.h"

static int s_level;
static bool s_configured;

static void hw_pin(void *ctx, bool high)
{
    (void)ctx;
    pin_t p = PIN_BL_EN;
    gpio_write(p, high);
    for (int i = 0; i < 1000 && gpio_read(p) != high; i++) { }   /* read back (bounded) */
}
static void hw_delay(void *ctx, uint32_t us) { (void)ctx; delay_us(us); }
static void hw_irq_off(void *ctx) { (void)ctx; __disable_irq(); }
static void hw_irq_on(void *ctx) { (void)ctx; __enable_irq(); }

static const bl_io_t s_io = { hw_pin, hw_delay, hw_irq_off, hw_irq_on, 0 };

static void ensure_output(void)
{
    if (s_configured) return;
    gpio_output(PIN_BL_EN, false, GPIO_PP, GPIO_SPEED_LOW);
    s_configured = true;
}

bool backlight_set(int edges)
{
    if (!bl_edges_valid(edges)) return false;
    ensure_output();
    bl_set_from_off(&s_io, edges);
    s_level = edges;
    return true;
}

void backlight_off(void)
{
    ensure_output();
    bl_off(&s_io);
    s_level = 0;
}

int backlight_level(void) { return s_level; }
