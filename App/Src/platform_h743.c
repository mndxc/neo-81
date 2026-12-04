/**
 * @file    platform_h743.c
 * @brief   platform.h for the main board (STM32H743): FreeRTOS, saved data
 *          on the W25Q128 (App/HW/Storage) when the charger allows it, the
 *          backlight.
 */

#include "platform.h"
#include "app_init.h"
#include "backlight.h"
#include "charger.h"
#include "power.h"
#include "storage.h"
#include "graph.h"

/*---------------------------------------------------------------------------
 * Saved data
 *--------------------------------------------------------------------------*/

const void *Platform_StoreRead(PlatformStore_t store)
{
    return Storage_Read(store);
}

bool Platform_StoreWrite(PlatformStore_t store, const void *data, size_t len)
{
    /* No erase or program on battery below the warning [IC_GUIDE §5 rule 7]. */
    if (!Charger_SaveAllowed()) return false;
    return Storage_Write(store, data, len);
}

/*---------------------------------------------------------------------------
 * Tasks
 *--------------------------------------------------------------------------*/

/* Timeout 0, so this is also safe from an interrupt (CMSIS-RTOS v2). */
bool Platform_PostToken(Token_t token)
{
    if (osMessageQueuePut(keypadQueueHandle, &token, 0, 0) != osOK) return false;
    App_NoteTokenPosted();
    return true;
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
    Power_Off();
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
