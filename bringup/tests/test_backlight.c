/* AW9364 pulse-count sequence [IC_GUIDE §6 Timing, Gotchas, Firmware rules 1-2]. */
#include <stdbool.h>
#include <stdint.h>
#include "test.h"
#include "backlight_seq.h"

/* A fake pin that records a timeline. */
typedef struct {
    uint64_t t_us;
    bool level, irq_masked;
    int rising, pin_writes;
    uint64_t last_change;
    uint64_t first_low_len, first_high_len, max_low_len;
    int lows_unmasked;   /* low phases that started with interrupts enabled */
    bool first_high_seen;
} fake_t;

static void f_pin(void *c, bool high)
{
    fake_t *f = c;
    f->pin_writes++;
    if (high == f->level) return;
    uint64_t len = f->t_us - f->last_change;
    if (!high) {                         /* high → low */
        if (f->rising == 1 && !f->first_high_seen) { f->first_high_len = len; f->first_high_seen = true; }
        if (f->rising >= 1 && !f->irq_masked) f->lows_unmasked++;
    } else {                             /* low → high */
        if (f->rising == 0) f->first_low_len = len;
        else if (len > f->max_low_len) f->max_low_len = len;
        f->rising++;
    }
    f->level = high;
    f->last_change = f->t_us;
}
static void f_delay(void *c, uint32_t us) { ((fake_t *)c)->t_us += us; }
static void f_off(void *c) { ((fake_t *)c)->irq_masked = true; }
static void f_on(void *c) { ((fake_t *)c)->irq_masked = false; }

static fake_t run(int edges, bool *ok)
{
    fake_t f;
    memset(&f, 0, sizeof f);
    f.level = true;                      /* worst case: EN already high (backlight on) */
    bl_io_t io = { f_pin, f_delay, f_off, f_on, &f };
    *ok = bl_set_from_off(&io, edges);
    f_delay(&f, 100);
    if (f.level && !f.first_high_seen && f.rising == 1) f.first_high_len = f.t_us - f.last_change;
    return f;
}

int main(void)
{
    bool ok;
    /* The rule itself, not the macro: 1-3 edges must be refused [IC_GUIDE §6 rule 2]. */
    EXPECT_EQ(BL_EDGES_MIN, 4, "minimum is 4 edges");
    EXPECT_EQ(BL_EDGES_MAX, 16, "maximum is 16 edges");
    for (int n = -1; n <= 3; n++) {
        fake_t f = run(n, &ok);
        EXPECT_FALSE(ok, "fewer than 4 edges refused");
        EXPECT_EQ(f.pin_writes, 0, "refused request doesn't touch the pin");
    }
    fake_t f17 = run(17, &ok);
    EXPECT_FALSE(ok, "17 edges refused (past 16 the count wraps)");
    EXPECT_EQ(f17.pin_writes, 0, "no pin activity for 17");

    for (int n = 4; n <= 16; n++) {
        fake_t f = run(n, &ok);
        EXPECT_TRUE(ok, "4..16 accepted");
        EXPECT_EQ(f.rising, n, "exactly n rising edges");
        EXPECT_TRUE(f.first_low_len >= 2500, "shutdown low >= 2.5 ms first");
        EXPECT_TRUE(f.first_high_len >= 50, "first high >= 50 us");
        if (n > 1) {
            EXPECT_TRUE(f.max_low_len >= 1 && f.max_low_len < 500, "every count low 0.5..500 us");
            EXPECT_EQ(f.lows_unmasked, 0, "every count low inside a critical section");
        }
        EXPECT_TRUE(f.level, "EN left high so the level holds");
        EXPECT_FALSE(f.irq_masked, "interrupts re-enabled at the end");
    }

    /* Current table [IC_GUIDE §6 "Brightness steps"] */
    EXPECT_EQ(bl_total_ma_x100(4, false), 6500, "n=4: 65 mA typ");
    EXPECT_EQ(bl_total_ma_x100(4, true), 7638, "n=4: <= 76 mA worst (under the panel's 80)");
    EXPECT_EQ(bl_total_ma_x100(1, true), 9400, "n=1: 94 mA worst: why n<4 is refused");
    EXPECT_TRUE(bl_total_ma_x100(3, true) > 8000, "n=3 worst case exceeds 80 mA");
    EXPECT_EQ(bl_total_ma_x100(16, false), 500, "n=16: 5 mA");
    TEST_DONE();
}
