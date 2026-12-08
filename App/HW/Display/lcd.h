/**
 * @file    lcd.h
 * @brief   The panel on the display carrier (ILI9341, 240 × 320 IPS) over
 *          the FMC as a 16-bit 8080 bus. IC_GUIDE §8.
 *
 * The calculator draws 320 × 240 landscape into the driver's frame. A
 * refresh starts on TE, the panel's vertical blank [rule 7], and sends the
 * changed rectangle in the panel's native row order (lcd_logic.h), ahead
 * of the scan, so it doesn't tear: chunk by chunk rotated into one of two
 * RAM buffers, which the MDMA writes while the CPU rotates the next
 * [IC_GUIDE §8 Firmware rule 6]. The CPU writes instead if the MDMA fails,
 * and a refresh goes ahead without TE if TE never comes. Only aligned
 * 16-bit writes reach the bus: no memcpy, no byte stores [rule 3].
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

/** The frame: 320 × 240 logical RGB565 pixels, row-major (150 KB in D2
 *  SRAM). LVGL draws into it (lv_port_disp.c, direct mode). */
#define LCD_FRAME_PX (320u * 240u)
uint16_t *Lcd_Frame(void);

/** Send a logical rectangle of the frame (inclusive corners): waits (≤ 20 ms)
 *  for TE, then writes it in the panel's native row order, ahead of the
 *  scan. Returns once the frame has been read: drawing may go on at once.
 *  After TE has been missed three times running it no longer waits. */
void Lcd_FlushFrame(int x0, int y0, int x1, int y1);

/** TE's rising edge (EXTI6, board_irq.c). */
void Lcd_TeFromIsr(void);

/** For the console: TE seen, and the MDMA in use. */
bool Lcd_TeOk(void);
bool Lcd_DmaOk(void);

/** For the console's "lcd cpu" / "lcd dma": refreshes by CPU writes, or by
 *  MDMA again, to tell a DMA or cache fault from a drawing one. Call under
 *  the LVGL lock (no Lcd_FlushFrame running). Returns Lcd_DmaOk(): false after
 *  "dma" too if the MDMA failed earlier (it stays off until a restart). */
bool Lcd_UseDma(bool on);

/** Display Off and Sleep In (GRAM kept, ≤ 100 µA); returns after the 120 ms
 *  Sleep In needs. Turn the backlight off first. [IC_GUIDE §8 Firmware rule 8] */
void Lcd_Sleep(void);

/** Sleep Out and Display On, no redraw needed. Waits out the 120 ms the panel
 *  needs after a Sleep In. Turn the backlight on after it. */
void Lcd_Wake(void);

#endif /* LCD_H */
