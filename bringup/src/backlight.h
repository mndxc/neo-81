/* backlight.h — program 3: AW9364 backlight on PD12. */
#ifndef BACKLIGHT_H
#define BACKLIGHT_H

#include <stdbool.h>

bool backlight_set(int edges);   /* false if edges outside 4..16 */
void backlight_off(void);
int  backlight_level(void);      /* 0 = off */

#endif
