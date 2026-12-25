/**
 * @file    platform_test.h
 * @brief   Test controls for the host platform (platform_test.c).
 */
#ifndef PLATFORM_TEST_H
#define PLATFORM_TEST_H

#include <stdbool.h>
#include "platform.h"

/** Take the next token a key press queued (Platform_PostToken). False when empty. */
bool PlatformTest_PopToken(Token_t *out);

/** Empty the token queue and erase both storage regions (all 0xFF). */
void PlatformTest_Reset(void);

/** How many times Platform_PowerOff() was called. */
int PlatformTest_PowerOffCount(void);

/** The last level passed to Platform_SetBrightness(), or -1 if never called. */
int PlatformTest_Brightness(void);

/** What Platform_BatteryLow() reports from now on (false at the start). */
void PlatformTest_SetBatteryLow(bool low);

#endif /* PLATFORM_TEST_H */
