/**
 * @file    flash_store.h
 * @brief   Saved data on NOR flash in rotating slots (pure, host-tested).
 *
 * IC_GUIDE §5 Firmware rules 5, 6 and 9. A region is `slots` slots of
 * `slot_bytes` (whole 4 KB sectors). Each slot: a 256-byte header page
 * (magic, sequence number, length, CRC-32 of the data), then the data from
 * the next page. A save programs the data first and the header last into a
 * slot erased beforehand, then reads it back. At load the valid copy with
 * the highest sequence number wins, so a save cut off at any point loses
 * only that save. The region's data lives in a RAM copy loaded once
 * (rule 9: the flash is touched only at boot and on save).
 */

#ifndef FLASH_STORE_H
#define FLASH_STORE_H

#include <stdbool.h>
#include <stdint.h>

#define FS_SECTOR_BYTES 4096u
#define FS_PAGE_BYTES   256u
#define FS_HEADER_BYTES FS_PAGE_BYTES /* data starts on the next page: 4-byte aligned quad reads */
#define FS_MAGIC        0x4E383153u   /* "N81S" */
#define FS_MAX_SLOTS    64u

/** The chip, as three operations; each returns false on a fault or timeout. */
typedef struct {
    bool (*read)(void *ctx, uint32_t addr, void *buf, uint32_t n);
    /** Program n ≤ 256 bytes within one page (NOR: only 1 → 0). */
    bool (*program)(void *ctx, uint32_t addr, const void *buf, uint32_t n);
    /** Erase the 4 KB sector at addr (to 0xFF). */
    bool (*erase)(void *ctx, uint32_t addr);
    void *ctx;
} fs_flash_t;

typedef struct {
    /* Set by the caller */
    uint32_t base;       /**< first address, sector-aligned */
    uint32_t slot_bytes; /**< a multiple of FS_SECTOR_BYTES */
    uint32_t slots;      /**< 2 to FS_MAX_SLOTS */
    uint8_t *ram;        /**< slot_bytes - FS_HEADER_BYTES bytes: the data, 0xFF past its end */
    /* Kept by the store */
    uint32_t seq;         /**< highest sequence number seen */
    int32_t  current;     /**< slot holding the data in ram, or -1 */
    uint32_t next;        /**< slot the next save goes to */
    bool     next_erased; /**< known blank: the save is program-only */
} fs_region_t;

/** Room for data in one slot. */
uint32_t fs_capacity(const fs_region_t *r);

/** Find the newest valid copy and load it into ram (0xFF everywhere if
 *  there is none), then pre-erase the slot after it. False on a flash fault
 *  (ram is then 0xFF and saving is still attempted later). */
bool fs_load(fs_region_t *r, const fs_flash_t *f);

/** Save len bytes (a multiple of 4, ≤ capacity) to the next slot and read
 *  it back; on success ram holds the data. Then pre-erases the slot after
 *  it. True if the copy on flash checks out, whatever the pre-erase did. */
bool fs_save(fs_region_t *r, const fs_flash_t *f, const void *data, uint32_t len);

#endif /* FLASH_STORE_H */
