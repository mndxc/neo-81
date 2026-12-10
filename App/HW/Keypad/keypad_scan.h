/**
 * @file    keypad_scan.h
 * @brief   The main board's keypad: the 10 × 5 matrix and the ON key (PA0),
 *          scanned every 5 ms by its own task. PIN_PLAN "Keypad", IC_GUIDE §9.
 *
 * Each debounced press goes to the calculator once (releases are not
 * reported), as the TI-81 key ID: Dispatch_HardwareKey(), or Calc_PressOn()
 * for ON. 2nd and ALPHA are press-and-release prefixes there, so no key
 * ever needs holding together with another. The newest key held repeats
 * (Dispatch_RepeatKey decides whether it does anything).
 */

#ifndef KEYPAD_SCAN_H
#define KEYPAD_SCAN_H

#include <stdbool.h>
#include "keypad_logic.h"

/** The keypad task's body (created by App_RTOS_Init). Never returns. */
void Keypad_Task(void *argument);

/** Press keys by name ("2nd x^2 2 ENTER", key_names.h; every name valid)
 *  on the keypad task, as if typed: each waits until the calculator has
 *  taken the last (at most 1 s, so a program waiting at Input doesn't stop
 *  the rest). keys must stay valid until Keypad_KeysDone(). From the USB
 *  console. */
void Keypad_RunKeys(const char *keys);
bool Keypad_KeysDone(void);

/** keys watch (the USB console): while on, the scan notes each press,
 *  repeat and ignored press (kp_watch_t) as it hands it on, or not, to the
 *  calculator; the keys still work. On empties what an earlier watch left. */
void Keypad_Watch(bool on);
/** The oldest note not yet taken; false if none. From the USB task only. */
bool Keypad_NextWatched(kp_watch_t *w);

/** The next ON press isn't a key press, only its release re-arms ON: for
 *  the press that wakes the calculator from Off. */
void Keypad_IgnoreOnUntilReleased(void);

#endif /* KEYPAD_SCAN_H */
