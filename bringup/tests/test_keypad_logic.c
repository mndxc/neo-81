/* Keypad decode and debounce. */
#include "test.h"
#include "keypad_logic.h"

static int feed(kp_state_t *s, const uint8_t raw[KP_ROWS], int scans, kp_event_t *ev)
{
    int total = 0;
    for (int i = 0; i < scans; i++) total += kp_update(s, raw, ev + total, 8);
    return total;
}

int main(void)
{
    kp_state_t s;
    kp_init(&s);
    uint8_t raw[KP_ROWS] = { 0 };
    kp_event_t ev[32];

    raw[6] = 1u << 2;                       /* R7C3 = "8" */
    EXPECT_EQ(feed(&s, raw, KP_DEBOUNCE_SCANS - 1, ev), 0, "no event before the debounce count");
    EXPECT_EQ(feed(&s, raw, 1, ev), 1, "press reported after 3 scans");
    EXPECT_EQ(ev[0].row, 6, "row");
    EXPECT_EQ(ev[0].col, 2, "col");
    EXPECT_TRUE(ev[0].pressed, "pressed");
    EXPECT_STREQ(kp_label(ev[0].row, ev[0].col), "8", "R7C3 is 8");
    EXPECT_EQ(feed(&s, raw, 10, ev), 0, "held key: no repeat events");

    /* A one-scan bounce is ignored */
    raw[6] = 0;
    EXPECT_EQ(feed(&s, raw, 1, ev), 0, "one open scan");
    raw[6] = 1u << 2;
    EXPECT_EQ(feed(&s, raw, 1, ev), 0, "back closed: bounce swallowed");
    raw[6] = 0;
    EXPECT_EQ(feed(&s, raw, 3, ev), 1, "release after 3 open scans");
    EXPECT_FALSE(ev[0].pressed, "release event");

    /* Labels: corners, arrows, ON [PIN_PLAN "Keypad", board file positions] */
    EXPECT_STREQ(kp_label(0, 0), "Y=", "R1C1");
    EXPECT_STREQ(kp_label(0, 4), "GRAPH", "R1C5");
    EXPECT_STREQ(kp_label(1, 3), "UP", "R2C4 is the top of the arrow cluster");
    EXPECT_STREQ(kp_label(1, 4), "RIGHT", "R2C5");
    EXPECT_STREQ(kp_label(2, 3), "LEFT", "R3C4");
    EXPECT_STREQ(kp_label(2, 4), "DOWN", "R3C5");
    EXPECT_STREQ(kp_label(KP_ON_ROW, KP_ON_COL), "ON", "R10C1 slot is ON (PA0)");
    EXPECT_STREQ(kp_label(9, 4), "ENTER", "R10C5");
    EXPECT_STREQ(kp_label(10, 0), "?", "out of range");
    int names = 0;
    for (int r = 0; r < KP_ROWS; r++)
        for (int c = 0; c < KP_COLS; c++)
            for (int r2 = 0; r2 < KP_ROWS; r2++)
                for (int c2 = 0; c2 < KP_COLS; c2++)
                    if ((r != r2 || c != c2) && !strcmp(kp_label(r, c), kp_label(r2, c2))) names++;
    EXPECT_EQ(names, 0, "50 distinct labels");

    /* Ghosting: three corners of a rectangle */
    uint8_t g[KP_ROWS] = { 0 };
    g[0] = 0x03; g[1] = 0x01;
    EXPECT_TRUE(kp_ghost_risk(g), "R1C1, R1C2, R2C1 -> R2C2 may ghost");
    uint8_t h[KP_ROWS] = { 0 };
    h[0] = 0x03; h[1] = 0x04;
    EXPECT_FALSE(kp_ghost_risk(h), "no shared column: no ghost");
    uint8_t o[KP_ROWS] = { 0 };
    o[9] = 0x01; o[0] = 0x03;
    EXPECT_FALSE(kp_ghost_risk(o), "ON isn't in the matrix");
    EXPECT_EQ(kp_count_pressed(g), 3, "count");
    TEST_DONE();
}
