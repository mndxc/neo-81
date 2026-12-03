/**
 * @file    test_backlight_seq.c
 * @brief   The AW9364 pulse-count sequence and the brightness levels
 *          [IC_GUIDE §6 Timing, Gotchas, Firmware rules 1, 2 and 7], against
 *          a fake pin that records the waveform.
 */

#include <string.h>
#include "unity.h"
#include "backlight_seq.h"

void setUp(void) {}
void tearDown(void) {}

typedef struct {
    uint64_t t_us, last_change;
    bool     level, irq_masked, first_high_seen;
    int      rising, pin_writes, lows_unmasked;
    uint64_t first_low_len, first_high_len, max_low_len;
} fake_t;

static void f_pin(void *c, bool high)
{
    fake_t *f = c;
    f->pin_writes++;
    if (high == f->level) return;
    uint64_t len = f->t_us - f->last_change;
    if (!high) {
        if (f->rising == 1 && !f->first_high_seen) {
            f->first_high_len  = len;
            f->first_high_seen = true;
        }
        if (f->rising >= 1 && !f->irq_masked) f->lows_unmasked++;
    } else {
        if (f->rising == 0) f->first_low_len = len;
        else if (len > f->max_low_len) f->max_low_len = len;
        f->rising++;
    }
    f->level       = high;
    f->last_change = f->t_us;
}
static void f_delay(void *c, uint32_t us) { ((fake_t *)c)->t_us += us; }
static void f_off(void *c) { ((fake_t *)c)->irq_masked = true; }
static void f_on(void *c) { ((fake_t *)c)->irq_masked = false; }

static fake_t run(int edges, bool *ok)
{
    fake_t f;
    memset(&f, 0, sizeof f);
    f.level    = true; /* worst case: EN already high (backlight on) */
    bl_io_t io = {f_pin, f_delay, f_off, f_on, &f};
    *ok        = bl_set_from_off(&io, edges);
    return f;
}

static void test_fewer_than_4_or_more_than_16_edges_refused(void)
{
    int bad[] = {-1, 0, 1, 2, 3, 17};
    for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        bool   ok;
        fake_t f = run(bad[i], &ok);
        TEST_ASSERT_FALSE(ok);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, f.pin_writes, "a refused request leaves the pin alone");
    }
}

static void test_waveform_for_every_valid_count(void)
{
    for (int n = BL_EDGES_MIN; n <= BL_EDGES_MAX; n++) {
        bool   ok;
        fake_t f = run(n, &ok);
        TEST_ASSERT_TRUE(ok);
        TEST_ASSERT_EQUAL_INT_MESSAGE(n, f.rising, "exactly n rising edges");
        TEST_ASSERT_TRUE_MESSAGE(f.first_low_len >= 2500, "shutdown low >= 2.5 ms first");
        TEST_ASSERT_TRUE_MESSAGE(f.first_high_len >= 50, "first high >= 50 us");
        TEST_ASSERT_TRUE_MESSAGE(f.max_low_len >= 1 && f.max_low_len < 500, "each count low 0.5-500 us");
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, f.lows_unmasked, "every count low inside a critical section");
        TEST_ASSERT_TRUE_MESSAGE(f.level, "EN left high so the level holds");
        TEST_ASSERT_FALSE_MESSAGE(f.irq_masked, "interrupts on again at the end");
    }
}

static void test_current_table(void)
{
    TEST_ASSERT_EQUAL_UINT32(6500, bl_total_ma_x100(4, false));
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(7638, bl_total_ma_x100(4, true), "n=4 worst case under the panel's 80 mA");
    TEST_ASSERT_EQUAL_UINT32_MESSAGE(9400, bl_total_ma_x100(1, true), "n=1: why fewer than 4 is refused");
    TEST_ASSERT_TRUE(bl_total_ma_x100(3, true) > 8000);
    TEST_ASSERT_EQUAL_UINT32(500, bl_total_ma_x100(16, false));
}

static void test_levels_map_inside_the_cap_and_get_brighter(void)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(16, bl_level_edges(0), "level 0: dimmest");
    TEST_ASSERT_EQUAL_INT_MESSAGE(4, bl_level_edges(BL_LEVELS - 1), "level 9: the 4-edge cap");
    for (int l = 0; l < BL_LEVELS; l++) {
        TEST_ASSERT_TRUE(bl_edges_valid(bl_level_edges(l)));
        if (l > 0) TEST_ASSERT_TRUE_MESSAGE(bl_level_edges(l) < bl_level_edges(l - 1), "each level brighter");
    }
    TEST_ASSERT_EQUAL_INT_MESSAGE(16, bl_level_edges(-3), "clamped low");
    TEST_ASSERT_EQUAL_INT_MESSAGE(4, bl_level_edges(42), "clamped high");
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_fewer_than_4_or_more_than_16_edges_refused);
    RUN_TEST(test_waveform_for_every_valid_count);
    RUN_TEST(test_current_table);
    RUN_TEST(test_levels_map_inside_the_cap_and_get_brighter);
    return UNITY_END();
}
