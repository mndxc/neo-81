/**
 * @file    thermal.h
 * @brief   The temperature guard: the MCU's own sensor (ADC3), read by the
 *          charger task once a second, and what it allows. Rules and
 *          thresholds: thermal_logic.h; why: hardware/THERMAL.md.
 *
 * The charger task calls Thermal_Poll and turns charging off and on
 * (CHG_CONFIG) from Thermal_ChargeAllowed. The Pi isn't guarded yet: no
 * Pi work until the rev 1 basics are proven (THERMAL.md).
 */

#ifndef THERMAL_H
#define THERMAL_H

#include <stdbool.h>
#include <stdint.h>

/** ADC3 on, calibrated, the sensor and VREFINT enabled. From the charger
 *  task's start (Charger_Init); again after a Standby boot is fine. */
void Thermal_Init(void);

/** Take a reading and update the guard. Charger task only. */
void Thermal_Poll(void);

/** True until a reading says otherwise, and stays true if the sensor
 *  can't be read (no worse than before the guard). */
bool Thermal_ChargeAllowed(void);

/** The last reading, for the console. False if there is none. */
bool Thermal_Last(int32_t *die_c10, uint32_t *vdda_mv);

#endif /* THERMAL_H */
