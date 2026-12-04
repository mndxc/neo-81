/**
 * @file    storage.h
 * @brief   The calculator's saved data on the W25Q128: the two
 *          PlatformStore_t regions as rotating slots (flash_store.c), each
 *          with a RAM copy loaded once at boot. IC_GUIDE §5.
 *
 * Layout: STATE at 0x000000, PROGRAMS at 0x080000, each 16 slots of 32 KB
 * (512 KB per region; the last sector, 0xFFF000, is bring-up's scratch).
 */

#ifndef STORAGE_H
#define STORAGE_H

#include <stdbool.h>
#include <stddef.h>
#include "platform.h"

/** Boot the chip and load both regions. Without the chip (wrong ID, no
 *  answer) the calculator runs on erased stores and saves fail. Call once,
 *  from a task, before anything reads the stores. */
bool Storage_Init(void);

/** The chip answered with the right ID at Storage_Init. */
bool Storage_IsPresent(void);

/** The region's RAM copy (0xFF where nothing was saved). */
const void *Storage_Read(PlatformStore_t store);

/** Save len bytes (a multiple of 4): true if the copy reads back intact. */
bool Storage_Write(PlatformStore_t store, const void *data, size_t len);

/** Before Stop / after wake: the chip's power-down (IC_GUIDE §5 rule 8). */
void Storage_Sleep(void);
void Storage_Wake(void);

#endif /* STORAGE_H */
