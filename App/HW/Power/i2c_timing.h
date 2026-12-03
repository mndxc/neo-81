/* i2c_timing.h — I2C_TIMINGR for I²C1 and the check of what it gives (pure).
 * The firmware loads I2C1_TIMINGR over CubeMX's own value (charger.c). */
#ifndef I2C_TIMING_H
#define I2C_TIMING_H

#include <stdint.h>

/* 100 kHz standard mode from a 100 MHz kernel clock (rcc_pclk1):
 * PRESC 9 → 100 ns ticks; SCLL 54 → 5.5 µs low; SCLH 45 → 4.6 µs high (≤ 99 kHz even before
 * the rise-time and sync delays the peripheral adds);
 * SCLDEL 11 → 1.2 µs data setup (covers the ≈ 0.3 µs rise of this 170 mm bus
 * plus 250 ns tSU;DAT); SDADEL 2 → 200 ns hold.
 * Why 100 kHz: the routed bus is ≈ 35 pF with 10 kΩ pull-ups, so fast mode
 * isn't reliable [IC_GUIDE §2 Parts R8/R9, Timing "I²C", Firmware]. */
#define I2C1_KERNEL_HZ 100000000u
#define I2C1_PRESC     9u
#define I2C1_SCLDEL    11u
#define I2C1_SDADEL    2u
#define I2C1_SCLH      45u
#define I2C1_SCLL      54u

#define I2C1_TIMINGR ((I2C1_PRESC << 28) | (I2C1_SCLDEL << 20) | (I2C1_SDADEL << 16) | \
                      (I2C1_SCLH << 8) | I2C1_SCLL)

typedef struct {
    uint32_t t_low_ns, t_high_ns, t_scldel_ns, t_sdadel_ns;
    uint32_t f_scl_max_hz;   /* upper bound: ignores rise time and sync delays */
} i2c_timing_t;

i2c_timing_t i2c_timing_decode(uint32_t timingr, uint32_t kernel_hz);

#endif
