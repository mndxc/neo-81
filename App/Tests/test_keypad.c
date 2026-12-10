/**
 * @file    test_keypad.c
 * @brief   The main board's keypad logic (keypad_logic.c: debounce, the
 *          matrix → TI-81 key ID map, ghosts, repeat timing) and the repeat
 *          rule on the whole calculator (Dispatch_RepeatKey).
 */

#include <string.h>
#include "unity.h"
#include "ui_test.h"
#include "keypad_logic.h"
#include "key_names.h"
#include "platform_test.h"
#include "ui_brightness.h"

void setUp(void) { UiTest_Start(); }
void tearDown(void) {}

/* ── Debounce: one event per change, after 3 steady scans ───────────────── */

static int feed(kp_state_t *s, int row, int col, bool down, int scans, kp_event_t *last)
{
    uint8_t raw[KP_ROWS] = {0};
    if (down) raw[row] = (uint8_t)(1u << col);
    int total = 0;
    for (int i = 0; i < scans; i++) {
        kp_event_t ev[8];
        int        n = kp_update(s, raw, ev, 8);
        if (n > 0 && last) *last = ev[n - 1];
        total += n;
    }
    return total;
}

static void test_press_reported_once_after_three_scans(void)
{
    kp_state_t s;
    kp_event_t e;
    kp_init(&s);
    TEST_ASSERT_EQUAL_INT(0, feed(&s, 3, 2, true, 2, &e));
    TEST_ASSERT_EQUAL_INT(1, feed(&s, 3, 2, true, 1, &e));
    TEST_ASSERT_TRUE(e.pressed);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, feed(&s, 3, 2, true, 100, &e), "held: no more events");
    TEST_ASSERT_EQUAL_INT(1, feed(&s, 3, 2, false, 3, &e));
    TEST_ASSERT_FALSE(e.pressed);
}

static void test_bounce_shorter_than_three_scans_ignored(void)
{
    kp_state_t s;
    kp_init(&s);
    for (int i = 0; i < 10; i++) {
        TEST_ASSERT_EQUAL_INT(0, feed(&s, 0, 0, true, 2, NULL));
        TEST_ASSERT_EQUAL_INT(0, feed(&s, 0, 0, false, 1, NULL));
    }
}

/* ── The map from the board's matrix to the TI-81's key IDs ─────────────── */

static void test_every_position_maps_to_the_key_its_label_names(void)
{
    uint8_t seen[KEYPAD_KEY_COUNT] = {0};
    for (int r = 0; r < KP_ROWS; r++)
        for (int c = 0; c < KP_COLS; c++) {
            if (r == KP_ON_ROW && c == KP_ON_COL) {
                TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, kp_key_id(r, c), "ON has its own path");
                continue;
            }
            uint8_t id = kp_key_id(r, c);
            TEST_ASSERT_EQUAL_UINT8_MESSAGE(KeyNames_Find(kp_label(r, c)), id, kp_label(r, c));
            TEST_ASSERT_NOT_EQUAL(0, id);
            TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, seen[id], "each key once");
            seen[id] = 1;
        }
    TEST_ASSERT_EQUAL_UINT8(0, kp_key_id(-1, 0));
    TEST_ASSERT_EQUAL_UINT8(0, kp_key_id(0, KP_COLS));
}

/* More changes in one scan than the caller has room for: it gets max_ev
 * events and nothing is written past them. */
static void test_events_capped_at_max_ev(void)
{
    kp_state_t s;
    kp_init(&s);
    uint8_t raw[KP_ROWS] = {0};
    raw[1]               = 0x07; /* three keys at once */
    kp_event_t ev[3];
    memset(ev, 0xA5, sizeof ev);
    int n = 0;
    for (int i = 0; i < KP_DEBOUNCE_SCANS; i++)
        n += kp_update(&s, raw, ev, 2);
    TEST_ASSERT_EQUAL_INT(2, n);
    TEST_ASSERT_EQUAL_HEX8_MESSAGE(0xA5, ev[2].row, "nothing past max_ev");
}

static void test_ghost_risk(void)
{
    uint8_t rows[KP_ROWS] = {0};
    rows[1]               = 0x03; /* two keys in one row: fine */
    TEST_ASSERT_FALSE(kp_ghost_risk(rows));
    rows[4] = 0x01; /* a third at a rectangle's corner */
    TEST_ASSERT_TRUE(kp_ghost_risk(rows));
    rows[4] = 0x03; /* all four corners of the rectangle */
    TEST_ASSERT_TRUE_MESSAGE(kp_ghost_risk(rows), "four corners");
    memset(rows, 0, sizeof rows);
    rows[KP_ON_ROW] = 0x03; /* ON (not in the matrix) and 0 */
    rows[2]         = 0x01;
    TEST_ASSERT_FALSE_MESSAGE(kp_ghost_risk(rows), "ON is left out");
}

/* ── Repeat timing ──────────────────────────────────────────────────────── */

static int repeats_in(kp_repeat_t *r, uint32_t ms)
{
    int n = 0;
    for (uint32_t t = 0; t < ms; t += 5)
        n += kp_repeat_tick(r, 5);
    return n;
}

static void test_repeat_after_400_ms_then_every_80(void)
{
    kp_repeat_t r = {0};
    kp_repeat_press(&r, 1, 3);
    TEST_ASSERT_EQUAL_INT(0, repeats_in(&r, 395));
    TEST_ASSERT_EQUAL_INT(1, repeats_in(&r, 5));
    TEST_ASSERT_EQUAL_INT(0, repeats_in(&r, 75));
    TEST_ASSERT_EQUAL_INT(1, repeats_in(&r, 5));
    TEST_ASSERT_EQUAL_INT(10, repeats_in(&r, 800));
}

static void test_repeat_stops_on_release_and_follows_the_newest_key(void)
{
    kp_repeat_t r = {0};
    kp_repeat_press(&r, 1, 3);
    kp_repeat_press(&r, 2, 4); /* a second key: it is the one that repeats */
    kp_repeat_release(&r, 1, 3);
    TEST_ASSERT_TRUE_MESSAGE(r.active, "releasing the older key changes nothing");
    kp_repeat_release(&r, 2, 4);
    TEST_ASSERT_EQUAL_INT(0, repeats_in(&r, 1000));
}

/* ── What a repeat does (Dispatch_RepeatKey) ────────────────────────────── */

static void hold(const char *key_after_prefixes, int repeats)
{
    UiTest_Press(key_after_prefixes);
    for (int i = 0; i < repeats; i++)
        UiTest_Repeat();
}

static void test_held_2nd_up_keeps_stepping_brightness(void)
{
    /* p. 1-5: press and release 2nd, then press and hold UP. */
    hold("2nd UP", 2);
    TEST_ASSERT_EQUAL_UINT8(BRIGHTNESS_DEFAULT + 3u, Brightness_Get());
    TEST_ASSERT_EQUAL_INT_MESSAGE(MODE_NORMAL, UiTest_Mode(), "never turns into a plain arrow");
}

static void test_held_arrow_repeats_the_cursor_move(void)
{
    /* In the MATH menu, DOWN and three repeats land on item 5, !: 4! = 24. */
    hold("4 MATH DOWN", 3);
    UiTest_Press("ENTER ENTER");
    TEST_ASSERT_EQUAL_STRING("24", UiTest_LastResult());
}

static void test_other_keys_do_not_repeat(void)
{
    hold("7", 5);
    UiTest_Press("ENTER");
    TEST_ASSERT_EQUAL_STRING("7", UiTest_LastResult());
    hold("2nd", 3); /* a prefix posts nothing, so nothing repeats */
    TEST_ASSERT_EQUAL_INT(MODE_2ND, UiTest_Mode());
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_press_reported_once_after_three_scans);
    RUN_TEST(test_bounce_shorter_than_three_scans_ignored);
    RUN_TEST(test_every_position_maps_to_the_key_its_label_names);
    RUN_TEST(test_ghost_risk);
    RUN_TEST(test_events_capped_at_max_ev);
    RUN_TEST(test_repeat_after_400_ms_then_every_80);
    RUN_TEST(test_repeat_stops_on_release_and_follows_the_newest_key);
    RUN_TEST(test_held_2nd_up_keeps_stepping_brightness);
    RUN_TEST(test_held_arrow_repeats_the_cursor_move);
    RUN_TEST(test_other_keys_do_not_repeat);
    return UNITY_END();
}
