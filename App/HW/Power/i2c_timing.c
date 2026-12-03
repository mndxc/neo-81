/* i2c_timing.c — decode I2C_TIMINGR (RM0433 I2C timing register). Pure. */
#include "i2c_timing.h"

i2c_timing_t i2c_timing_decode(uint32_t timingr, uint32_t kernel_hz)
{
    uint32_t     presc     = (timingr >> 28) & 0xFu;
    uint32_t     scldel    = (timingr >> 20) & 0xFu;
    uint32_t     sdadel    = (timingr >> 16) & 0xFu;
    uint32_t     sclh      = (timingr >> 8) & 0xFFu;
    uint32_t     scll      = timingr & 0xFFu;
    uint64_t     tpresc_ps = (uint64_t)(presc + 1u) * 1000000000000ull / kernel_hz;
    i2c_timing_t t;
    t.t_low_ns     = (uint32_t)((scll + 1u) * tpresc_ps / 1000u);
    t.t_high_ns    = (uint32_t)((sclh + 1u) * tpresc_ps / 1000u);
    t.t_scldel_ns  = (uint32_t)((scldel + 1u) * tpresc_ps / 1000u);
    t.t_sdadel_ns  = (uint32_t)(sdadel * tpresc_ps / 1000u);
    t.f_scl_max_hz = 1000000000u / (t.t_low_ns + t.t_high_ns);
    return t;
}
