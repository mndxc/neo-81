/**
 * @file    power.h
 * @brief   The low-power off: Stop, the RTC check-ins, Standby, and the
 *          boot that tells them apart. Decisions in power_logic.c; the
 *          rules are IC_GUIDE §9 Firmware (and §5, §6, §8 for what goes
 *          to sleep first).
 *
 * While on, the core sleeps whenever no task is ready (Power_Idle, the
 * FreeRTOS idle hook): Sleep mode, every clock running, so any interrupt
 * wakes it (the 1 ms ticks, USB, the charger's INT, the panel's TE).
 *
 * The off runs on the render task (Power_Poll), which owns the panel,
 * backlight, charger and Pi, so nothing else is mid-transfer on them; the
 * calculator task asks with Power_Off and waits.
 */

#ifndef POWER_H
#define POWER_H

#include <stdbool.h>

/** The FreeRTOS idle hook (freertos.c): Sleep until the next interrupt.
 *  No tickless idle: the SysTick (FreeRTOS) and TIM6 (HAL) ticks still
 *  come every 1 ms, so every timed wait runs as before. */
void Power_Idle(void);

/** First thing on the render task. A boot that only the RTC caused (from
 *  Standby, ON not pressed) re-checks the charger and goes back to Standby
 *  without returning; any other boot stops the RTC wake-up and returns. */
void Power_Boot(void);

/** From the calculator task, state already saved: turn off, and return
 *  once ON has woken it from Stop. From Standby it never returns (ON is
 *  then a cold boot). */
void Power_Off(void);

/** An off has been asked for and ON hasn't ended it yet. From any task. */
bool Power_OffPending(void);

/** From the calculator task, state already saved: the Pi off (asked, then
 *  forced after its timeout), USB disconnected, backlight off, then the
 *  reset into the ROM bootloader. Never returns. */
void Power_RestartToDfu(void) __attribute__((noreturn));

/** Call every few ms from the render loop: carries out a Power_Off or a
 *  Power_RestartToDfu. */
void Power_Poll(void);

#endif /* POWER_H */
