/**
 * @file    sim_keys.h
 * @brief   PC keyboard → TI-81 key presses for the simulator.
 */
#ifndef SIM_KEYS_H
#define SIM_KEYS_H

#include <stdbool.h>
#include <SDL.h>

/** Turn one SDL keyboard or text event into TI-81 key presses (Dispatch_HardwareKey). */
void SimKeys_Handle(const SDL_Event *e);

/**
 * Press one key by name, for scripts: a key name from key_names.h ("ENTER",
 * "2nd", "x^2"...) or one character that can be typed ("A" goes through
 * ALPHA). False if it is neither.
 */
bool SimKeys_PressNamed(const char *name);

/**
 * Press the keys the web page queued (its on-screen keypad calls the
 * exported Web_PressKey). Does nothing on the desktop.
 */
void SimKeys_PressQueued(void);

/** The key help printed at start-up. */
void SimKeys_PrintHelp(void);

#endif /* SIM_KEYS_H */
