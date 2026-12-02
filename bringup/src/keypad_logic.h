/* keypad_logic.h — 10 × 5 matrix decode, debounce and key names (pure, host-tested). */
#ifndef KEYPAD_LOGIC_H
#define KEYPAD_LOGIC_H

#include <stdint.h>
#include <stdbool.h>

#define KP_ROWS 10
#define KP_COLS 5
#define KP_DEBOUNCE_SCANS 3        /* a change must hold for 3 scans (15 ms at 5 ms) */

/* Row 10 / Col 1 is not in the matrix: it's the ON key, read on PA0
 * [PIN_PLAN "Keypad", IC_GUIDE §9 Parts SW101]. The scan puts PA0 there. */
#define KP_ON_ROW 9
#define KP_ON_COL 0

typedef struct {
    uint8_t stable[KP_ROWS];               /* debounced state, bit c = column c */
    uint8_t count[KP_ROWS][KP_COLS];
} kp_state_t;

typedef struct {
    uint8_t row, col;                      /* 0-based */
    bool pressed;
} kp_event_t;

void kp_init(kp_state_t *s);
/* raw[r] bit c = key (r, c) closed in this scan. Returns the number of events. */
int kp_update(kp_state_t *s, const uint8_t raw[KP_ROWS], kp_event_t *ev, int max_ev);
const char *kp_label(int row, int col);
/* Three closed keys on the corners of a rectangle make the fourth corner read
 * as closed (no diodes in the matrix). True if the state could hold a ghost. */
bool kp_ghost_risk(const uint8_t rows[KP_ROWS]);
int kp_count_pressed(const uint8_t rows[KP_ROWS]);

#endif
