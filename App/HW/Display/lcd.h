/**
 * @file    lcd.h
 * @brief   The panel on the display carrier (ILI9341, 240 × 320 IPS) over
 *          the FMC as a 16-bit 8080 bus. IC_GUIDE §8.
 *
 * The calculator draws 320 × 240 landscape; this driver rotates each strip
 * into the panel's native order (lcd_logic.h). Only aligned 16-bit writes
 * reach the bus: no memcpy, no byte stores [IC_GUIDE §8 Firmware rule 3].
 */

#ifndef LCD_H
#define LCD_H

#include <stdbool.h>
#include <stdint.h>

/**
 * Hardware reset, ID check, init sequence, Sleep Out, a black frame, then
 * Display On. Takes ≈ 130 ms; call from a task (it uses osDelay). The
 * backlight stays off: it is turned on after the first real frame.
 * Returns false if the panel didn't answer with its ID (cable unplugged or
 * mis-seated): the calculator carries on, drawing nothing.
 */
bool Lcd_Init(void);

/** True if Lcd_Init() found the panel. */
bool Lcd_IsPresent(void);

/** Write a logical rectangle (inclusive corners, row-major RGB565 pixels). */
void Lcd_Flush(int x0, int y0, int x1, int y1, const uint16_t *pixels);

/** Display Off and Sleep In (GRAM kept, ≤ 100 µA); returns after the 120 ms
 *  Sleep In needs. Turn the backlight off first. [IC_GUIDE §8 Firmware rule 8] */
void Lcd_Sleep(void);

/** Sleep Out and Display On, no redraw needed. Waits out the 120 ms the panel
 *  needs after a Sleep In. Turn the backlight on after it. */
void Lcd_Wake(void);

#endif /* LCD_H */
