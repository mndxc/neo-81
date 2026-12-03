/**
 * @file    backlight.h
 * @brief   The panel's backlight: AW9364 pulse-count dimming on PD12
 *          (BL_EN). IC_GUIDE §6.
 *
 * The level is the user's 0–9 brightness (backlight_seq.h). The backlight
 * stays dark until Backlight_On(), which the start-up calls once the panel
 * shows its first frame [IC_GUIDE §6 Firmware rule 4].
 */

#ifndef BACKLIGHT_H
#define BACKLIGHT_H

#include <stdbool.h>

/** Light the backlight at the current level. */
void Backlight_On(void);

/** PD12 low: the AW9364 shuts down after ≤ 2.5 ms and draws ≤ 1 µA.
 *  Call before Stop or ship mode [IC_GUIDE §6 Firmware rule 5]. */
void Backlight_Off(void);

/** Set the level, 0–9. If lit, re-counts from off now (a ≈ 3 ms dark gap,
 *  IC_GUIDE §6 Firmware rule 3); otherwise it applies at Backlight_On(). */
void Backlight_SetLevel(int level);

#endif /* BACKLIGHT_H */
