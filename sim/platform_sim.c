/**
 * @file    platform_sim.c
 * @brief   platform.h for the desktop simulator: SDL, files.
 *
 * One thread: the main loop runs LVGL and the calculator in turn, so the
 * LVGL lock is not needed. Saved data goes to two files in the working
 * directory (in the browser, /save, which the page keeps in IndexedDB).
 */

#include <stdio.h>
#include <string.h>
#include <SDL.h>
#include "lvgl.h"
#include "platform.h"
#include "web.h"

#define STORE_BYTES  (32u * 1024u)
#define QUEUE_LEN    32u
#define GRAPH_PIXELS (240u * 320u)

static const char *const k_store_file[PLATFORM_STORE_COUNT] = {
    [PLATFORM_STORE_STATE]    = "neo81-state.bin",
    [PLATFORM_STORE_PROGRAMS] = "neo81-programs.bin",
};

static uint8_t  s_store[PLATFORM_STORE_COUNT][STORE_BYTES];
static bool     s_loaded[PLATFORM_STORE_COUNT];
static Token_t  s_queue[QUEUE_LEN];
static unsigned s_head, s_count;
static uint16_t s_graph[PLATFORM_FRAME_COUNT][GRAPH_PIXELS];

const void *Platform_StoreRead(PlatformStore_t store)
{
    if (!s_loaded[store]) {
        memset(s_store[store], 0xFF, STORE_BYTES);   /* never written: erased */
        FILE *f = fopen(k_store_file[store], "rb");
        if (f != NULL) {
            (void)fread(s_store[store], 1, STORE_BYTES, f);
            fclose(f);
        }
        s_loaded[store] = true;
    }
    return s_store[store];
}

bool Platform_StoreWrite(PlatformStore_t store, const void *data, size_t len)
{
    if (store >= PLATFORM_STORE_COUNT || len > STORE_BYTES || len % 4u != 0u) return false;
    memset(s_store[store], 0xFF, STORE_BYTES);
    memcpy(s_store[store], data, len);
    s_loaded[store] = true;
    FILE *f         = fopen(k_store_file[store], "wb");
    if (f == NULL) return false;
    bool ok = fwrite(data, 1, len, f) == len;
    ok      = (fclose(f) == 0) && ok;
    SimWeb_Saved();
    return ok;
}

bool Platform_PostToken(Token_t token)
{
    if (s_count == QUEUE_LEN) return false;
    s_queue[(s_head + s_count++) % QUEUE_LEN] = token;
    return true;
}

/** The next queued token, for the main loop. */
bool PlatformSim_PopToken(Token_t *out)
{
    if (s_count == 0) return false;
    *out   = s_queue[s_head];
    s_head = (s_head + 1u) % QUEUE_LEN;
    s_count--;
    return true;
}

void Platform_LvglLock(void) {}
void Platform_LvglUnlock(void) {}

/* A running program calls Platform_Delay(0) after every line: keep the
 * window alive (and the keyboard read, so CLEAR can stop it) about 60
 * times a second. */
void Platform_Delay(uint32_t ms)
{
    static uint32_t last_frame;
    uint32_t        now = SDL_GetTicks();
    if (ms > 0 || now - last_frame >= 16u) {
        SimWeb_PressQueued();
        lv_timer_handler();
        last_frame = now;
        if (ms == 0) SimWeb_Yield();   /* the browser: let the page draw and take clicks */
    }
    if (ms > 0) SDL_Delay(ms);
}

void Platform_PowerOff(void)
{
    printf("2nd ON: state saved to %s and %s\n",
           k_store_file[PLATFORM_STORE_STATE], k_store_file[PLATFORM_STORE_PROGRAMS]);
}

/* The simulator has no backlight: the level shows only in the indicator. */
void Platform_SetBrightness(uint8_t level) { (void)level; }

/* No battery: --low-battery shows the warning. */
static bool s_battery_low;
void        PlatformSim_SetBatteryLow(void) { s_battery_low = true; }
bool        Platform_BatteryLow(void) { return s_battery_low; }

uint16_t *Platform_GraphFrame(PlatformFrame_t frame) { return s_graph[frame]; }
