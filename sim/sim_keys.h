/**
 * @file    sim_keys.h
 * @brief   PC keyboard → TI-81 key presses for the simulator.
 */
#ifndef SIM_KEYS_H
#define SIM_KEYS_H

#include <stdbool.h>
#include <SDL.h>

/** Turn one SDL keyboard or text event into TI-81 key presses (Process_Hardware_Key). */
void SimKeys_Handle(const SDL_Event *e);

/**
 * Press one key by name, for scripts: a character that can be typed
 * ("7", "+", "A"), or a key name: ENTER CLEAR DEL INS 2nd ALPHA UP DOWN
 * LEFT RIGHT Y= RANGE ZOOM TRACE GRAPH MATH MATRX PRGM VARS MODE SIN COS
 * TAN LOG LN x^2 x^-1 EE X|T STO (-). False if the name is unknown.
 */
bool SimKeys_PressNamed(const char *name);

/** The key help printed at start-up. */
void SimKeys_PrintHelp(void);

#endif /* SIM_KEYS_H */
