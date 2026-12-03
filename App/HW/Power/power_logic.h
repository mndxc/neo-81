/**
 * @file    power_logic.h
 * @brief   The low-power off's decisions (pure, host-tested): when APD is
 *          due, what a wake-up from Stop means, when Stop gives way to
 *          Standby, and what kind of boot this is. IC_GUIDE §9.
 *
 * Off is Stop first (RAM kept, [ON] resumes at once), with the RTC waking
 * the chip every OFF_CHECK_S to re-read the USB-C source (charging while
 * off follows a charger plugged in later). After OFF_STANDBY_AFTER_S in
 * Stop it drops to Standby (≈ 0.2 mA instead of ≈ 1.5 mA); the RTC keeps
 * waking it, each time a short boot that sets the input limit and goes
 * back to Standby without lighting anything. [ON] from Standby is a cold
 * boot with the saved state.
 */

#ifndef POWER_LOGIC_H
#define POWER_LOGIC_H

#include <stdbool.h>
#include <stdint.h>

#define APD_MS              (5u * 60u * 1000u) /* "about five minutes" [guidebook p. 1-4] */
#define OFF_CHECK_S         600u               /* the RTC wake-up period while off */
#define OFF_STANDBY_AFTER_S (4u * 3600u)       /* Stop for this long, then Standby */
#define ON_RELEASE_MS       50u                /* ON high this long before arming the wake */
#define ON_PRESS_MS         20u                /* ON still low this long after a wake: a press */

typedef enum {
    OFF_STOP_AGAIN,          /* nothing (a stray edge): straight back to Stop */
    OFF_RESUME,              /* ON: wake everything up */
    OFF_CHECK_THEN_STOP,     /* the timer: charger check, then Stop again */
    OFF_CHECK_THEN_STANDBY,  /* the timer, and Stop has lasted long enough */
} off_action_t;

typedef struct {
    uint32_t stopped_s; /* time in Stop so far, counted in timer wakes */
} off_state_t;

/** Start of an off. */
void off_begin(off_state_t *st);

/** After a wake from Stop: on_pressed = PA0 still low after ON_PRESS_MS;
 *  timer = the RTC wake-up flag. ON wins over the timer. */
off_action_t off_wake(off_state_t *st, bool on_pressed, bool timer);

/** APD is due after APD_MS without a key, unless a program is running. */
bool apd_due(uint32_t idle_ms, bool program_running);

typedef enum {
    BOOT_NORMAL,      /* power-on, reset, or ON from Standby */
    BOOT_TIMER_CHECK, /* the RTC woke Standby: check the charger, back to Standby */
} boot_kind_t;

/** What woke the chip: from_standby = PWR SBF; timer = RTC WUTF; pin =
 *  PWR WKUPF1 (ON); on_low = PA0 low now. Anything that might be the user
 *  is a normal boot. */
boot_kind_t boot_kind(bool from_standby, bool timer, bool pin, bool on_low);

#endif /* POWER_LOGIC_H */
