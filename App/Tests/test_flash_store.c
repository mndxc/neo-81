/**
 * @file    test_flash_store.c
 * @brief   The rotating-slot store (flash_store.c) on a fake NOR flash that
 *          enforces NOR rules (program only 1 → 0, within a page; erase by
 *          4 KB sector), including a power cut at every step of a save
 *          [IC_GUIDE §5 Firmware rules 5, 6; Still to verify 4].
 */

#include <string.h>
#include "unity.h"
#include "flash_store.h"

#define SLOT_BYTES (8u * 1024u)
#define SLOTS      4u
#define FLASH_SIZE (SLOT_BYTES * SLOTS)

typedef struct {
    uint8_t mem[FLASH_SIZE];
    int     ops_left;   /* < 0: no power cut; 0: the power is gone */
    int     erases, programs;
    int     early_erases; /* erases before the first program since the count was reset */
    bool    nor_violation;
} fake_t;

static fake_t  s_chip;
static uint8_t s_ram[SLOT_BYTES - FS_HEADER_BYTES];

static bool alive(fake_t *c)
{
    if (c->ops_left < 0) return true;
    if (c->ops_left == 0) return false;
    c->ops_left--;
    return true;
}

static bool f_read(void *ctx, uint32_t addr, void *buf, uint32_t n)
{
    fake_t *c = ctx;
    if (c->ops_left == 0 || addr + n > FLASH_SIZE) return false;
    memcpy(buf, c->mem + addr, n);
    return true;
}

static bool f_program(void *ctx, uint32_t addr, const void *buf, uint32_t n)
{
    fake_t *c = ctx;
    if (n == 0 || n > FS_PAGE_BYTES || addr / FS_PAGE_BYTES != (addr + n - 1) / FS_PAGE_BYTES)
        c->nor_violation = true;
    bool cut_now = c->ops_left == 1; /* the power goes during this page */
    if (!alive(c)) return false;
    const uint8_t *b = buf;
    uint32_t       k = cut_now ? n / 2 : n;   /* a cut page is half written */
    for (uint32_t i = 0; i < k; i++) {
        if ((c->mem[addr + i] & b[i]) != b[i]) c->nor_violation = true; /* 0 → 1 needs an erase */
        c->mem[addr + i] &= b[i];
    }
    c->programs++;
    return !cut_now;
}

static bool f_erase(void *ctx, uint32_t addr)
{
    fake_t *c = ctx;
    if (addr % FS_SECTOR_BYTES != 0) c->nor_violation = true;
    bool cut_now = c->ops_left == 1;
    if (!alive(c)) return false;
    /* A cut erase leaves the sector half erased (and so not blank). */
    memset(c->mem + addr, 0xFF, cut_now ? FS_SECTOR_BYTES / 2 : FS_SECTOR_BYTES);
    if (c->programs == 0) c->early_erases++;
    c->erases++;
    return !cut_now;
}

static const fs_flash_t s_flash = {f_read, f_program, f_erase, &s_chip};

static fs_region_t region(void)
{
    fs_region_t r = {0};
    r.base        = 0;
    r.slot_bytes  = SLOT_BYTES;
    r.slots       = SLOTS;
    r.ram         = s_ram;
    return r;
}

static void fill(uint32_t *buf, uint32_t words, uint32_t seed)
{
    for (uint32_t i = 0; i < words; i++)
        buf[i] = seed * 2654435761u + i;
}

void setUp(void)
{
    memset(&s_chip, 0xFF, sizeof s_chip.mem);
    s_chip.ops_left      = -1;
    s_chip.erases        = 0;
    s_chip.early_erases  = 0;
    s_chip.programs      = 0;
    s_chip.nor_violation = false;
}
void tearDown(void) { TEST_ASSERT_FALSE_MESSAGE(s_chip.nor_violation, "the store broke a NOR rule"); }

/* ── Basics ─────────────────────────────────────────────────────────────── */

static void test_blank_flash_loads_as_erased(void)
{
    fs_region_t r = region();
    TEST_ASSERT_TRUE(fs_load(&r, &s_flash));
    TEST_ASSERT_EQUAL_INT(-1, r.current);
    for (uint32_t i = 0; i < fs_capacity(&r); i++)
        TEST_ASSERT_EQUAL_HEX8(0xFF, s_ram[i]);
}

static void test_save_then_reload(void)
{
    static uint32_t data[1000];
    fill(data, 1000, 1);
    fs_region_t r = region();
    fs_load(&r, &s_flash);
    TEST_ASSERT_TRUE(fs_save(&r, &s_flash, data, sizeof data));
    TEST_ASSERT_EQUAL_MEMORY(data, s_ram, sizeof data);

    memset(s_ram, 0, sizeof s_ram); /* power cycle */
    fs_region_t r2 = region();
    TEST_ASSERT_TRUE(fs_load(&r2, &s_flash));
    TEST_ASSERT_EQUAL_MEMORY(data, s_ram, sizeof data);
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0xFF, s_ram[sizeof data], "0xFF past the data");
}

static void test_save_is_program_only_after_the_pre_erase(void)
{
    /* Rule 6: the [2nd][ON] save mustn't wait for an erase. */
    static uint32_t data[500];
    fs_region_t     r = region();
    fs_load(&r, &s_flash);
    for (int i = 0; i < 6; i++) {
        fill(data, 500, (uint32_t)i);
        TEST_ASSERT_TRUE(r.next_erased);
        s_chip.programs     = 0;
        s_chip.early_erases = 0;
        TEST_ASSERT_TRUE(fs_save(&r, &s_flash, data, sizeof data));
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, s_chip.early_erases, "no erase before the data is written");
        TEST_ASSERT_TRUE_MESSAGE(r.next_erased, "the slot after it erased for next time");
        fs_region_t again = region();
        fs_load(&again, &s_flash);
        TEST_ASSERT_EQUAL_MEMORY(data, s_ram, sizeof data);
        r = again;
    }
}

static void test_saves_rotate_and_the_newest_wins(void)
{
    static uint32_t data[64];
    fs_region_t     r = region();
    fs_load(&r, &s_flash);
    for (uint32_t i = 0; i < SLOTS * 3 + 1; i++) {
        fill(data, 64, i);
        TEST_ASSERT_TRUE(fs_save(&r, &s_flash, data, sizeof data));
        TEST_ASSERT_EQUAL_INT_MESSAGE((int)(i % SLOTS), r.current, "each save to the next slot");
    }
    fs_region_t r2 = region();
    fs_load(&r2, &s_flash);
    TEST_ASSERT_EQUAL_MEMORY(data, s_ram, sizeof data);
}

static void test_corrupt_newest_falls_back_to_the_one_before(void)
{
    static uint32_t a[64], b[64];
    fill(a, 64, 10);
    fill(b, 64, 11);
    fs_region_t r = region();
    fs_load(&r, &s_flash);
    fs_save(&r, &s_flash, a, sizeof a);
    fs_save(&r, &s_flash, b, sizeof b);
    s_chip.mem[(uint32_t)r.current * SLOT_BYTES + FS_HEADER_BYTES + 5] ^= 0x10; /* one bit */

    fs_region_t r2 = region();
    fs_load(&r2, &s_flash);
    TEST_ASSERT_EQUAL_MEMORY(a, s_ram, sizeof a);
    /* The next save goes past the bad copy, with a higher number. */
    TEST_ASSERT_TRUE(fs_save(&r2, &s_flash, b, sizeof b));
    fs_region_t r3 = region();
    fs_load(&r3, &s_flash);
    TEST_ASSERT_EQUAL_MEMORY(b, s_ram, sizeof b);
}

static void test_bad_lengths_refused(void)
{
    static uint32_t data[4];
    fs_region_t     r = region();
    fs_load(&r, &s_flash);
    TEST_ASSERT_FALSE(fs_save(&r, &s_flash, data, 6));
    TEST_ASSERT_FALSE(fs_save(&r, &s_flash, data, fs_capacity(&r) + 4));
}

/* ── A power cut at every step of a save ────────────────────────────────── */

static void test_power_cut_anywhere_loses_only_that_save(void)
{
    static uint32_t a[700], b[700];
    fill(a, 700, 20);
    fill(b, 700, 21);
    int steps = 0, saw_old = 0, saw_new = 0;
    for (int cut = 1;; cut++) {
        setUp();
        fs_region_t r = region();
        fs_load(&r, &s_flash);
        fs_save(&r, &s_flash, a, sizeof a);
        /* Cover a save that has to erase too: mark the next slot dirty. */
        if (cut % 2) {
            s_chip.mem[r.next * SLOT_BYTES + 100] = 0;
            r.next_erased                         = false;
        }

        s_chip.ops_left = cut;
        bool done       = fs_save(&r, &s_flash, b, sizeof b);
        bool finished   = s_chip.ops_left != 0;
        s_chip.ops_left = -1;

        memset(s_ram, 0, sizeof s_ram); /* reboot */
        fs_region_t again = region();
        fs_load(&again, &s_flash);
        bool is_old = memcmp(s_ram, a, sizeof a) == 0;
        bool is_new = memcmp(s_ram, b, sizeof b) == 0;
        TEST_ASSERT_TRUE_MESSAGE(is_old || is_new, "after a cut: the old copy or the new one, never neither");
        if (done) TEST_ASSERT_TRUE_MESSAGE(is_new, "a save reported done must be the one loaded");
        saw_old += is_old;
        saw_new += is_new;

        /* And the store still works afterwards. */
        TEST_ASSERT_TRUE(fs_save(&again, &s_flash, a, sizeof a));
        steps++;
        if (finished) break;
    }
    TEST_ASSERT_TRUE(steps > 10);
    TEST_ASSERT_TRUE(saw_old > 0 && saw_new > 0);
    TEST_ASSERT_FALSE(s_chip.nor_violation);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_blank_flash_loads_as_erased);
    RUN_TEST(test_save_then_reload);
    RUN_TEST(test_save_is_program_only_after_the_pre_erase);
    RUN_TEST(test_saves_rotate_and_the_newest_wins);
    RUN_TEST(test_corrupt_newest_falls_back_to_the_one_before);
    RUN_TEST(test_bad_lengths_refused);
    RUN_TEST(test_power_cut_anywhere_loses_only_that_save);
    return UNITY_END();
}
