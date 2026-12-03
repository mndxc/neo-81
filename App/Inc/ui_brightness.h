/**
 * @file    ui_brightness.h
 * @brief   Screen brightness: [2nd][UP] / [2nd][DOWN], a 0–9 level shown in
 *          the upper right while adjusting, kept across power-off.
 *
 * The TI-81's display-contrast keys (guidebook p. 1-5) adjust the backlight
 * on this board (DEVIATIONS: "Display contrast adjustment"). UP is brighter.
 */

#ifndef UI_BRIGHTNESS_H
#define UI_BRIGHTNESS_H

#include <stdbool.h>
#include <stdint.h>
#include "keypad_map.h"

#define BRIGHTNESS_LEVELS  10u
#define BRIGHTNESS_DEFAULT 6u /* RESET and a block saved before the level existed */

/** Create the (hidden) indicator. Call once, LVGL locked. */
void Brightness_Init(void);

/** The current level, 0 (dimmest) to 9. */
uint8_t Brightness_Get(void);

/** Set the level (clamped to 0–9) and pass it to the platform. */
void Brightness_Set(uint8_t level);

/** TOKEN_BRIGHT_UP / TOKEN_BRIGHT_DOWN: step and show the level. Any other
 *  token returns false and hides the indicator. Locks LVGL itself. */
bool Brightness_HandleKey(Token_t t);

#endif /* UI_BRIGHTNESS_H */
