/**
 * @file    platform_h743.c
 * @brief   platform.h for the main board (STM32H743): FreeRTOS, internal RAM.
 *
 * Saved data is meant for the W25Q128 (IC_GUIDE §5); until that driver is
 * in, each store is a RAM copy that starts erased, so nothing survives a
 * reset yet.
 */

#include "platform.h"
#include "app_init.h"
#include "backlight.h"
#include "graph.h"
#include <string.h>

/*---------------------------------------------------------------------------
 * Saved data
 *--------------------------------------------------------------------------*/

#define STORE_BYTES (32u * 1024u)   /* each block fits: persist ≈ 4 KB, programs ≈ 20 KB */

static uint8_t s_store[PLATFORM_STORE_COUNT][STORE_BYTES];
static bool    s_store_ready;

static void store_init(void)
{
    if (s_store_ready) return;
    memset(s_store, 0xFF, sizeof(s_store));
    s_store_ready = true;
}

const void *Platform_StoreRead(PlatformStore_t store)
{
    store_init();
    return s_store[store];
}

bool Platform_StoreWrite(PlatformStore_t store, const void *data, size_t len)
{
    store_init();
    if (store >= PLATFORM_STORE_COUNT || len > STORE_BYTES || len % 4u != 0u) return false;
    memset(s_store[store], 0xFF, STORE_BYTES);
    memcpy(s_store[store], data, len);
    return true;
}

/*---------------------------------------------------------------------------
 * Tasks
 *--------------------------------------------------------------------------*/

/* Timeout 0, so this is also safe from an interrupt (CMSIS-RTOS v2). */
bool Platform_PostToken(Token_t token)
{
    return osMessageQueuePut(keypadQueueHandle, &token, 0, 0) == osOK;
}

void Platform_LvglLock(void)
{
    if (xLVGL_Mutex != NULL) xSemaphoreTake(xLVGL_Mutex, portMAX_DELAY);
}

void Platform_LvglUnlock(void)
{
    if (xLVGL_Mutex != NULL) xSemaphoreGive(xLVGL_Mutex);
}

void Platform_Delay(uint32_t ms)
{
    osDelay(ms);
}

void Platform_PowerOff(void)
{
    Power_DisplayBlankAndMessage();
}

void Platform_SetBrightness(uint8_t level)
{
    Backlight_SetLevel(level);
}

/*---------------------------------------------------------------------------
 * Memory: the plot and clean frames in AXI SRAM (.bss), the DRAW layer in
 * D2 SRAM beside the LVGL heap (STM32H743VG_neo81.ld).
 *--------------------------------------------------------------------------*/

#define FRAME_PIXELS ((size_t)GRAPH_W * GRAPH_H)

static uint16_t s_plot[FRAME_PIXELS];
static uint16_t s_clean[FRAME_PIXELS];
static uint16_t s_draw[FRAME_PIXELS] __attribute__((section(".ram_d2")));

uint16_t *Platform_GraphFrame(PlatformFrame_t frame)
{
    static uint16_t *const k_frame[PLATFORM_FRAME_COUNT] = {
        [PLATFORM_FRAME_PLOT]  = s_plot,
        [PLATFORM_FRAME_CLEAN] = s_clean,
        [PLATFORM_FRAME_DRAW]  = s_draw,
    };
    return k_frame[frame];
}
