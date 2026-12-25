/**
 * @file    ui_battery.h
 * @brief   The low-battery warning: a small battery in the upper right of
 *          every screen while the platform reports the battery low.
 *
 * The TI-81 has none (its display dims, guidebook p. 1-5): DEVIATIONS
 * "Low-battery warning". It takes no keys and blocks none.
 */

#ifndef UI_BATTERY_H
#define UI_BATTERY_H

/** Create the (hidden) battery and the once-a-second check. Call once,
 *  LVGL locked. */
void Battery_Init(void);

#endif /* UI_BATTERY_H */
