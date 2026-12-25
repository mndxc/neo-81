/**
 * @file    platform_test.c
 * @brief   platform.h for host tests: storage in memory, a token FIFO, no
 *          tasks (delays do nothing).
 *
 * The LVGL lock is the board's non-recursive mutex: taking it while it is
 * held deadlocks the board, and giving it back unheld is a bug too. Here
 * either one stops the test at once, with the reason.
 */

#include <execinfo.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform_test.h"

#define STORE_BYTES  (32u * 1024u)
#define QUEUE_LEN    16u
#define GRAPH_PIXELS (240u * 320u)   /* at least GRAPH_W × GRAPH_H */

static uint8_t  s_store[PLATFORM_STORE_COUNT][STORE_BYTES];
static bool     s_store_ready;
static Token_t  s_queue[QUEUE_LEN];
static unsigned s_head, s_count;
static int      s_power_offs;
static uint16_t s_graph[PLATFORM_FRAME_COUNT][GRAPH_PIXELS];

static void erase_all(void)
{
    memset(s_store, 0xFF, sizeof(s_store));
    s_store_ready = true;
}

const void *Platform_StoreRead(PlatformStore_t store)
{
    if (!s_store_ready) erase_all();
    return s_store[store];
}

bool Platform_StoreWrite(PlatformStore_t store, const void *data, size_t len)
{
    if (!s_store_ready) erase_all();
    if (store >= PLATFORM_STORE_COUNT || len > STORE_BYTES || len % 4u != 0u) return false;
    memset(s_store[store], 0xFF, STORE_BYTES);
    memcpy(s_store[store], data, len);
    return true;
}

bool Platform_PostToken(Token_t token)
{
    if (s_count == QUEUE_LEN) return false;
    s_queue[(s_head + s_count++) % QUEUE_LEN] = token;
    return true;
}

bool PlatformTest_PopToken(Token_t *out)
{
    if (s_count == 0) return false;
    *out   = s_queue[s_head];
    s_head = (s_head + 1u) % QUEUE_LEN;
    s_count--;
    return true;
}

void PlatformTest_Reset(void)
{
    s_head = s_count = 0;
    s_power_offs     = 0;
    erase_all();
}

int PlatformTest_PowerOffCount(void) { return s_power_offs; }

static bool s_lvgl_locked;
void        Platform_LvglLock(void)
{
    if (s_lvgl_locked) {
        fprintf(stderr, "Platform_LvglLock: already held (the board deadlocks here)\n");
        {
            void *b[12];
            backtrace_symbols_fd(b, backtrace(b, 12), 2);
        }
        abort();
    }
    s_lvgl_locked = true;
}
void Platform_LvglUnlock(void)
{
    if (!s_lvgl_locked) {
        fprintf(stderr, "Platform_LvglUnlock: not held\n");
        abort();
    }
    s_lvgl_locked = false;
}
void        Platform_Delay(uint32_t ms) { (void)ms; }
void        Platform_PowerOff(void) { s_power_offs++; }
static int  s_brightness = -1;
void        Platform_SetBrightness(uint8_t level) { s_brightness = level; }
int         PlatformTest_Brightness(void) { return s_brightness; }
static bool s_battery_low;
bool        Platform_BatteryLow(void) { return s_battery_low; }
void        PlatformTest_SetBatteryLow(bool low) { s_battery_low = low; }
uint16_t   *Platform_GraphFrame(PlatformFrame_t frame) { return s_graph[frame]; }
