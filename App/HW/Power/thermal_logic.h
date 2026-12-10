/**
 * @file    thermal_logic.h
 * @brief   The temperature guard (pure, host-tested): the MCU's sensor
 *          reading to °C, and what that temperature still allows.
 *          hardware/THERMAL.md "What to do about it".
 *
 * Rev 1 has no battery thermometer (REV1_SCOPE decision 2), so the MCU's
 * die stands in for the cell: the cell lies 0.8 mm under the board. The
 * die runs warmer than the cell while the MCU works, so it trips early
 * when hot and late when cold; THERMAL_DIE_OFFSET_C10 takes that off once
 * the closed-case bench test (THERMAL.md "Measuring it") has measured it.
 */

#ifndef THERMAL_LOGIC_H
#define THERMAL_LOGIC_H

#include <stdbool.h>
#include <stdint.h>

/* Temperatures are in tenths of a degree C. */

/** Die minus cell, while running. 0 until measured: the guard errs early
 *  on heat, which is the safe side. 🔶 */
#define THERMAL_DIE_OFFSET_C10 0

/* LiPo charging window, 0–45 °C typical 🔶 (check the chosen cell's
 * sheet): stop at the edges, resume 5 °C inside them. */
#define THERMAL_CHARGE_HOT_C10         450
#define THERMAL_CHARGE_HOT_RESUME_C10  400
#define THERMAL_CHARGE_COLD_C10        20
#define THERMAL_CHARGE_COLD_RESUME_C10 50

/** The factory calibration, read once from system memory [ST-DS T93]. */
typedef struct {
    uint16_t ts_cal1;     /* sensor at 30 °C, VDDA 3.3 V, 16-bit */
    uint16_t ts_cal2;     /* sensor at cal2_temp_c */
    int32_t  cal2_temp_c; /* 110 or 130: see thermal.c */
    uint16_t vrefint_cal; /* VREFINT at VDDA 3.3 V, 16-bit */
} thermal_cal_t;

/** False if the calibration can't be right (blank or cal1 ≥ cal2). */
bool thermal_cal_ok(const thermal_cal_t *cal);

/** Die temperature from the sensor and VREFINT readings (16-bit), each
 *  taken at the same VDDA: the VREFINT reading cancels VDDA out. Only
 *  with thermal_cal_ok and vref_raw > 0. */
int32_t thermal_die_c10(uint32_t ts_raw, uint32_t vref_raw, const thermal_cal_t *cal);

/** VDDA in mV from the VREFINT reading, for the console. */
uint32_t thermal_vdda_mv(uint32_t vref_raw, uint16_t vrefint_cal);

/** What the temperature allows. True until a reading says otherwise. */
typedef struct {
    bool charge_ok;
} thermal_guard_t;

void thermal_guard_init(thermal_guard_t *g);

/** One reading of the cell's estimated temperature: charging stops at
 *  either edge and resumes only past its resume point. */
void thermal_guard_step(thermal_guard_t *g, int32_t cell_c10);

#endif /* THERMAL_LOGIC_H */
