/* keypad.h — program 5: scan the 50 keys and print them. */
#ifndef KEYPAD_H
#define KEYPAD_H

#include <stdint.h>
#include "keypad_logic.h"

void keypad_init(void);
void keypad_scan_raw(uint8_t raw[KP_ROWS]);
void keypad_run(void);      /* prints presses until a character arrives on the console */

#endif
