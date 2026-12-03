/**
 * @file    flash_store.c
 * @brief   See flash_store.h. Pure: runs over any fs_flash_t.
 */

#include "flash_store.h"
#include "crc32.h"
#include <string.h>

typedef struct {
    uint32_t magic, seq, len, crc;
} header_t;

static uint32_t slot_addr(const fs_region_t *r, uint32_t slot)
{
    return r->base + slot * r->slot_bytes;
}

uint32_t fs_capacity(const fs_region_t *r)
{
    return r->slot_bytes - FS_HEADER_BYTES;
}

static bool slot_blank(const fs_region_t *r, const fs_flash_t *f, uint32_t slot)
{
    uint32_t buf[FS_PAGE_BYTES / 4];
    for (uint32_t off = 0; off < r->slot_bytes; off += FS_PAGE_BYTES) {
        if (!f->read(f->ctx, slot_addr(r, slot) + off, buf, FS_PAGE_BYTES)) return false;
        for (uint32_t i = 0; i < FS_PAGE_BYTES / 4; i++)
            if (buf[i] != 0xFFFFFFFFu) return false;
    }
    return true;
}

static bool erase_slot(const fs_region_t *r, const fs_flash_t *f, uint32_t slot)
{
    for (uint32_t off = 0; off < r->slot_bytes; off += FS_SECTOR_BYTES)
        if (!f->erase(f->ctx, slot_addr(r, slot) + off)) return false;
    return true;
}

/* Make sure r->next is blank: erase it unless it reads blank already. */
static void prepare_next(fs_region_t *r, const fs_flash_t *f)
{
    r->next_erased = slot_blank(r, f, r->next) || (erase_slot(r, f, r->next) && slot_blank(r, f, r->next));
}

static bool header_plausible(const fs_region_t *r, const header_t *h)
{
    return h->magic == FS_MAGIC && h->len % 4u == 0u && h->len <= fs_capacity(r);
}

/* Read a slot's data into ram and check it against its header's CRC. */
static bool load_slot(fs_region_t *r, const fs_flash_t *f, uint32_t slot, const header_t *h)
{
    memset(r->ram, 0xFF, fs_capacity(r));
    if (h->len > 0 && !f->read(f->ctx, slot_addr(r, slot) + FS_HEADER_BYTES, r->ram, h->len)) return false;
    return Crc32_Compute(r->ram, h->len) == h->crc;
}

bool fs_load(fs_region_t *r, const fs_flash_t *f)
{
    header_t h[FS_MAX_SLOTS];
    uint32_t n  = r->slots < FS_MAX_SLOTS ? r->slots : FS_MAX_SLOTS;
    bool     ok = true;

    r->seq     = 0;
    r->current = -1;
    for (uint32_t s = 0; s < n; s++) {
        if (!f->read(f->ctx, slot_addr(r, s), &h[s], sizeof h[s])) {
            ok         = false;
            h[s].magic = 0;
        }
        if (header_plausible(r, &h[s]) && h[s].seq > r->seq) r->seq = h[s].seq;
    }

    /* Newest first: of the plausible headers below `below`, the highest. */
    uint32_t below = UINT32_MAX;
    for (;;) {
        int32_t best = -1;
        for (uint32_t s = 0; s < n; s++)
            if (header_plausible(r, &h[s]) && h[s].seq < below && (best < 0 || h[s].seq > h[best].seq))
                best = (int32_t)s;
        if (best < 0) break;
        if (load_slot(r, f, (uint32_t)best, &h[best])) {
            r->current = best;
            break;
        }
        below = h[best].seq;
    }
    if (r->current < 0) memset(r->ram, 0xFF, fs_capacity(r));

    r->next = r->current < 0 ? 0u : ((uint32_t)r->current + 1u) % r->slots;
    prepare_next(r, f);
    return ok;
}

/* Read the slot back and compare it with what was meant to be written. */
static bool verify_copy(const fs_region_t *r, const fs_flash_t *f, uint32_t slot, const header_t *h,
                        const uint8_t *data)
{
    header_t got;
    if (!f->read(f->ctx, slot_addr(r, slot), &got, sizeof got)) return false;
    if (memcmp(&got, h, sizeof got) != 0) return false;
    uint8_t page[FS_PAGE_BYTES];
    for (uint32_t off = 0; off < h->len; off += FS_PAGE_BYTES) {
        uint32_t k = h->len - off < FS_PAGE_BYTES ? h->len - off : FS_PAGE_BYTES;
        if (!f->read(f->ctx, slot_addr(r, slot) + FS_HEADER_BYTES + off, page, k)) return false;
        if (memcmp(page, data + off, k) != 0) return false;
    }
    return true;
}

bool fs_save(fs_region_t *r, const fs_flash_t *f, const void *data, uint32_t len)
{
    if (len % 4u != 0u || len > fs_capacity(r)) return false;
    const uint8_t *d    = data;
    uint32_t       slot = r->next;
    uint32_t       addr = slot_addr(r, slot);

    if (!r->next_erased && !erase_slot(r, f, slot)) return false;
    r->next_erased = false; /* whatever happens now, it isn't blank */

    /* The data, a page at a time, then the header: a copy without its header
     * is never taken for a save. */
    for (uint32_t off = 0; off < len; off += FS_PAGE_BYTES) {
        uint32_t k = len - off < FS_PAGE_BYTES ? len - off : FS_PAGE_BYTES;
        if (!f->program(f->ctx, addr + FS_HEADER_BYTES + off, d + off, k)) return false;
    }
    header_t h = {FS_MAGIC, r->seq + 1u, len, Crc32_Compute(d, len)};
    if (!f->program(f->ctx, addr, &h, sizeof h)) return false;
    if (!verify_copy(r, f, slot, &h, d)) {
        /* A bad copy with a good header: move past it. Load would skip it
         * on its CRC, but it mustn't become "newest" in our own bookkeeping. */
        r->seq  = h.seq;
        r->next = (slot + 1u) % r->slots;
        return false;
    }

    memmove(r->ram, d, len);
    memset(r->ram + len, 0xFF, fs_capacity(r) - len);
    r->seq     = h.seq;
    r->current = (int32_t)slot;
    r->next    = (slot + 1u) % r->slots;
    prepare_next(r, f);
    return true;
}
