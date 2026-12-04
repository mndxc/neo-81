/**
 * @file    storage.c
 * @brief   See storage.h. Glue between flash_store.c and w25q.c.
 * IC_GUIDE §5 rule 7 (no erase or program below the low-battery warning)
 * is checked by the caller, platform_h743.c, through the charger.
 */

#include "storage.h"
#include "flash_store.h"
#include "w25q.h"
#include <string.h>

#define SLOT_BYTES   (32u * 1024u)
#define SLOTS        16u
#define REGION_BYTES (SLOT_BYTES * SLOTS)

static uint8_t     s_ram[PLATFORM_STORE_COUNT][SLOT_BYTES - FS_HEADER_BYTES];
static fs_region_t s_region[PLATFORM_STORE_COUNT];
static bool        s_chip_ok;

static bool f_read(void *ctx, uint32_t addr, void *buf, uint32_t n)
{
    (void)ctx;
    return W25q_Read(addr, buf, n);
}

static bool f_program(void *ctx, uint32_t addr, const void *buf, uint32_t n)
{
    (void)ctx;
    return W25q_Program(addr, buf, n);
}

static bool f_erase(void *ctx, uint32_t addr)
{
    (void)ctx;
    return W25q_EraseSector(addr);
}

static const fs_flash_t s_flash = {f_read, f_program, f_erase, NULL};

bool Storage_Init(void)
{
    for (int i = 0; i < PLATFORM_STORE_COUNT; i++) {
        s_region[i].base       = (uint32_t)i * REGION_BYTES;
        s_region[i].slot_bytes = SLOT_BYTES;
        s_region[i].slots      = SLOTS;
        s_region[i].ram        = s_ram[i];
        memset(s_ram[i], 0xFF, sizeof s_ram[i]);
    }
    s_chip_ok = W25q_Boot();
    if (!s_chip_ok) return false; /* never erase on a bad ID [IC_GUIDE §5 rule 2] */
    bool ok = true;
    for (int i = 0; i < PLATFORM_STORE_COUNT; i++)
        ok = fs_load(&s_region[i], &s_flash) && ok;
    return ok;
}

bool Storage_IsPresent(void) { return s_chip_ok; }

const void *Storage_Read(PlatformStore_t store)
{
    return store < PLATFORM_STORE_COUNT ? s_ram[store] : NULL;
}

bool Storage_Write(PlatformStore_t store, const void *data, size_t len)
{
    if (!s_chip_ok || store >= PLATFORM_STORE_COUNT) return false;
    return fs_save(&s_region[store], &s_flash, data, (uint32_t)len);
}

void Storage_Sleep(void)
{
    if (s_chip_ok) W25q_Sleep();
}

void Storage_Wake(void)
{
    if (s_chip_ok) W25q_Wake();
}
