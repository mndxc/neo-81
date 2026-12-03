/**
 * @file    platform_f429.c
 * @brief   platform.h for the STM32F429 Discovery: FreeRTOS, HAL FLASH, SDRAM.
 */

#include "platform.h"
#include "app_common.h"
#include "app_init.h"
#include "main.h"
#include "cmsis_os.h"
#include <string.h>

/*---------------------------------------------------------------------------
 * Saved data: one 128 KB FLASH sector per region
 *
 * STM32F429 sector map: sectors 0–3 16 KB, 4 64 KB, 5–11 128 KB (bank 1),
 * then bank 2 the same. The linker caps the firmware at 896 KB (sectors
 * 0–10), so sector 11 and sector 12 are free.
 *--------------------------------------------------------------------------*/

static const struct {
    uint32_t addr;
    uint32_t sector;
} k_store[PLATFORM_STORE_COUNT] = {
    [PLATFORM_STORE_STATE]    = {0x080E0000u, FLASH_SECTOR_11},
    [PLATFORM_STORE_PROGRAMS] = {0x08100000u, FLASH_SECTOR_12},
};

const void *Platform_StoreRead(PlatformStore_t store)
{
    return (const void *)k_store[store].addr;
}

/* Erase and program run from RAM: the CPU cannot fetch from FLASH while a
 * sector of the same bank is being erased. */
__attribute__((section(".RamFunc"))) static void flash_erase_and_write(uint32_t addr, uint32_t sector,
                                                                       const uint32_t *words, size_t n_words)
{
    FLASH_EraseInitTypeDef e = {
        .TypeErase    = FLASH_TYPEERASE_SECTORS,
        .Sector       = sector,
        .NbSectors    = 1,
        .VoltageRange = FLASH_VOLTAGE_RANGE_3,   /* 2.7–3.6 V, 32-bit writes */
    };
    uint32_t sector_error = 0;
    HAL_FLASH_Unlock();
    HAL_FLASHEx_Erase(&e, &sector_error);
    for (size_t i = 0; i < n_words; i++)
        HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr + i * 4u, (uint64_t)words[i]);
    HAL_FLASH_Lock();
}

bool Platform_StoreWrite(PlatformStore_t store, const void *data, size_t len)
{
    if (store >= PLATFORM_STORE_COUNT || len % 4u != 0u) return false;
    flash_erase_and_write(k_store[store].addr, k_store[store].sector,
                          (const uint32_t *)data, len / 4u);
    return memcmp((const void *)k_store[store].addr, data, len) == 0;
}

/*---------------------------------------------------------------------------
 * Tasks
 *--------------------------------------------------------------------------*/

bool Platform_PostToken(Token_t token)
{
    return xQueueSend(keypadQueueHandle, &token, 0) == pdPASS;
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

/* The Discovery board cannot hold its display dark in Stop mode, so the
 * prototype blanks the screen and waits for ON instead (Power_EnterStop()
 * is the real thing, for the H743 board). */
void Platform_PowerOff(void)
{
    Power_DisplayBlankAndMessage();
}

/*---------------------------------------------------------------------------
 * Memory
 *--------------------------------------------------------------------------*/

/* SDRAM: LCD framebuffer at 0xD0000000 (150 KB), then the plot and clean
 * frames, LVGL's heap at 0xD0070800 (128 KB, .sdram in the linker script),
 * then the DRAW layer. */
uint16_t *Platform_GraphFrame(PlatformFrame_t frame)
{
    static uint16_t *const k_frame[PLATFORM_FRAME_COUNT] = {
        [PLATFORM_FRAME_PLOT]  = (uint16_t *)0xD0025800u,
        [PLATFORM_FRAME_CLEAN] = (uint16_t *)0xD004B000u,
        [PLATFORM_FRAME_DRAW]  = (uint16_t *)0xD0090800u,
    };
    return k_frame[frame];
}
