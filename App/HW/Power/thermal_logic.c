/**
 * @file    thermal_logic.c
 * @brief   See thermal_logic.h. Pure.
 */

#include "thermal_logic.h"

#define CAL_VDDA_MV 3300u
#define CAL1_TEMP_C 30

bool thermal_cal_ok(const thermal_cal_t *cal)
{
    return cal->ts_cal1 != 0u && cal->ts_cal1 != 0xFFFFu && cal->ts_cal2 != 0xFFFFu && cal->ts_cal1 < cal->ts_cal2 &&
           cal->vrefint_cal != 0u && cal->vrefint_cal != 0xFFFFu && cal->cal2_temp_c > CAL1_TEMP_C;
}

int32_t thermal_die_c10(uint32_t ts_raw, uint32_t vref_raw, const thermal_cal_t *cal)
{
    /* The sensor reading as it would be at VDDA 3.3 V: raw × VDDA / 3300,
     * with VDDA = 3300 × VREFINT_CAL / vref_raw [RM0433 "Temperature
     * sensor", "Calculating the actual VDDA"]. */
    int64_t ts33 = ((int64_t)ts_raw * cal->vrefint_cal * 1000 + vref_raw / 2u) / vref_raw; /* × 1000 */
    int64_t num  = (ts33 - (int64_t)cal->ts_cal1 * 1000) * (cal->cal2_temp_c - CAL1_TEMP_C) * 10;
    int64_t den  = ((int64_t)cal->ts_cal2 - cal->ts_cal1) * 1000;
    int64_t q    = (num >= 0 ? num + den / 2 : num - den / 2) / den; /* rounded */
    return (int32_t)q + CAL1_TEMP_C * 10;
}

uint32_t thermal_vdda_mv(uint32_t vref_raw, uint16_t vrefint_cal)
{
    if (vref_raw == 0u) return 0u;
    return (uint32_t)(((uint64_t)CAL_VDDA_MV * vrefint_cal + vref_raw / 2u) / vref_raw);
}

void thermal_guard_init(thermal_guard_t *g)
{
    g->charge_ok = true;
}

void thermal_guard_step(thermal_guard_t *g, int32_t t)
{
    if (g->charge_ok) g->charge_ok = t < THERMAL_CHARGE_HOT_C10 && t >= THERMAL_CHARGE_COLD_C10;
    else g->charge_ok = t <= THERMAL_CHARGE_HOT_RESUME_C10 && t >= THERMAL_CHARGE_COLD_RESUME_C10;
}
