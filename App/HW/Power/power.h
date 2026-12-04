/**
 * @file    power.h
 * @brief   The low-power off: Stop, the RTC check-ins, Standby, and the
 *          boot that tells them apart. Decisions in power_logic.c; the
 *          rules are IC_GUIDE §9 Firmware (and §5, §6, §8 for what goes
 *          to sleep first).
 *
 * The off runs on the render task (Power_Poll), which owns the panel,
 * backlight, charger and Pi, so nothing else is mid-transfer on them; the
 * calculator task asks with Power_Off and waits.
 */

#ifndef POWER_H
#define POWER_H

/** First thing on the render task. A boot that only the RTC caused (from
 *  Standby, ON not pressed) re-checks the charger and goes back to Standby
 *  without returning; any other boot stops the RTC wake-up and returns. */
void Power_Boot(void);

/** From the calculator task, state already saved: turn off, and return
 *  once ON has woken it from Stop. From Standby it never returns (ON is
 *  then a cold boot). */
void Power_Off(void);

/** From the calculator task, state already saved: the Pi off (asked, then
 *  forced after its timeout), USB disconnected, backlight off, then the
 *  reset into the ROM bootloader. Never returns. */
void Power_RestartToDfu(void) __attribute__((noreturn));

/** Call every few ms from the render loop: carries out a Power_Off or a
 *  Power_RestartToDfu. */
void Power_Poll(void);

#endif /* POWER_H */
