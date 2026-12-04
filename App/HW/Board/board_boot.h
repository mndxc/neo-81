/**
 * @file    board_boot.h
 * @brief   Chip setup the CubeMX code leaves to firmware on purpose
 *          (h743/README.md "Left to firmware"): RAM sections, the D-cache,
 *          the silicon-revision rules, the LSE and the CRS. IC_GUIDE §1.
 */

#ifndef BOARD_BOOT_H
#define BOARD_BOOT_H

#include <stdint.h>

/** From main() USER CODE 1, before anything else: clocks for the D2 SRAMs,
 *  and the .dtcm section zeroed (the startup code only zeroes .bss). */
void Board_EarlyInit(void);

/** From main() USER CODE SysInit, after SystemClock_Config() and before the
 *  MX_*_Init calls: the QUADSPI errata sequence (ES0392 2.7.4), D-cache on,
 *  the cycle counter, REV_ID read, LSE started (not waited for), CRS started
 *  where it can be. */
void Board_Init(void);

/** Call every few ms (the render loop): once the LSE runs, start the CRS on
 *  it if this revision needs that. Returns at once otherwise. */
void Board_Poll(void);

/** Busy-wait at least us microseconds (the DWT cycle counter, started by
 *  Board_Init). For the few µs-scale waits: backlight pulses, key settling. */
void Board_DelayUs(uint32_t us);

/** Reset into the ROM USB DFU bootloader (0483:df11). Never returns.
 *  The caller has saved, turned the Pi and backlight off [IC_GUIDE §1
 *  Gotchas "USB DFU", §4]. */
void Board_RestartToDfu(void) __attribute__((noreturn));

/** DBGMCU_IDC REV_ID, read by Board_Init(): 0x1003 = Y, 0x2003 = V. */
uint16_t Board_RevId(void);

#endif /* BOARD_BOOT_H */
