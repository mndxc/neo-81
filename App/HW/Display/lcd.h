/**
 * @file    lcd.h
 * @brief   The panel on the display carrier (ILI9341, 240 × 320 IPS) over
 *          the FMC as a 16-bit 8080 bus. IC_GUIDE §8.
 *
 * The calculator draws 320 × 240 landscape; this driver rotates each strip
 * into the panel's native order (lcd_logic.h), in one of two RAM buffers,
 * and the MDMA writes it to the panel while LVGL draws the next strip
 * [IC_GUIDE §8 Firmware rule 6]. A refresh starts on TE, the panel's
 * vertical blank [rule 7]. The CPU writes instead if the MDMA fails, and a
 * refresh goes ahead without TE if TE never comes. Only aligned 16-bit
 * writes reach the bus: no memcpy, no byte stores [rule 3].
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

/** The most pixels one Lcd_Flush takes by DMA: LVGL's 10-row strip. */
#define LCD_FLUSH_MAX_PX (320u * 10u)

/** Write a logical rectangle (inclusive corners, row-major RGB565 pixels).
 *  Returns once the pixels are copied: pixels may be reused at once. */
void Lcd_Flush(int x0, int y0, int x1, int y1, const uint16_t *pixels);

/** Wait (≤ 20 ms) for TE's rising edge, the start of the panel's vertical
 *  blank: call before a refresh's first Lcd_Flush. Returns at once once TE
 *  has been missed three times running (no TE: the cable, or a panel that
 *  doesn't drive it). */
void Lcd_WaitVBlank(void);

/** TE's rising edge (EXTI6, board_irq.c). */
void Lcd_TeFromIsr(void);

/** For the console: TE seen, and the MDMA in use. */
bool Lcd_TeOk(void);
bool Lcd_DmaOk(void);

/** For the console's "lcd cpu" / "lcd dma": strips by CPU writes, or by
 *  MDMA again, to tell a DMA or cache fault from a drawing one. Call under
 *  the LVGL lock (no Lcd_Flush running). Returns Lcd_DmaOk(): false after
 *  "dma" too if the MDMA failed earlier (it stays off until a restart). */
bool Lcd_UseDma(bool on);

/** Display Off and Sleep In (GRAM kept, ≤ 100 µA); returns after the 120 ms
 *  Sleep In needs. Turn the backlight off first. [IC_GUIDE §8 Firmware rule 8] */
void Lcd_Sleep(void);

/** Sleep Out and Display On, no redraw needed. Waits out the 120 ms the panel
 *  needs after a Sleep In. Turn the backlight on after it. */
void Lcd_Wake(void);

#endif /* LCD_H */
