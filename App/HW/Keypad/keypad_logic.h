/* keypad_logic.h — the main board's 10 × 5 matrix: debounce, key names, the
 * TI-81 key ID of each position, ghost check and auto-repeat timing (pure,
 * host-tested). Used by App/HW/Keypad/keypad_scan.c and by bringup/. */
#ifndef KEYPAD_LOGIC_H
#define KEYPAD_LOGIC_H

#include <stdint.h>
#include <stdbool.h>

#define KP_ROWS           10
#define KP_COLS           5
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
    bool    pressed;
} kp_event_t;

void kp_init(kp_state_t *s);
/* raw[r] bit c = key (r, c) closed in this scan. Returns the number of events. */
int         kp_update(kp_state_t *s, const uint8_t raw[KP_ROWS], kp_event_t *ev, int max_ev);
const char *kp_label(int row, int col);
/* Three closed keys on the corners of a rectangle make the fourth corner read
 * as closed (no diodes in the matrix). True if the state could hold a ghost. */
bool kp_ghost_risk(const uint8_t rows[KP_ROWS]);
int  kp_count_pressed(const uint8_t rows[KP_ROWS]);

/* The TI-81 key ID (keypad.h) at a matrix position, what the calculator,
 * the simulator and the tests all speak. 0 for the ON slot (ON has its own
 * path, Calc_PressOn) and for positions outside the matrix. */
uint8_t kp_key_id(int row, int col);

/* Auto-repeat of the newest key held: the first repeat 400 ms after the
 * press, then every 80 ms, the prototype's timing. Which keys actually
 * repeat is the calculator's call (Dispatch_RepeatKey): this only times. */
#define KP_REPEAT_DELAY_MS 400u
#define KP_REPEAT_RATE_MS  80u

typedef struct {
    bool     active;
    uint8_t  row, col;
    uint32_t held_ms;                      /* since the press */
    uint32_t next_ms;                      /* held_ms at which the next repeat is due */
} kp_repeat_t;

/* What the scan did with a key, for the console's keys watch (one per
 * press or repeat, alongside the call that hands it to the calculator). */
typedef enum {
    KP_WATCH_PRESS,   /* to the calculator: Dispatch_HardwareKey, or Calc_PressOn for ON */
    KP_WATCH_REPEAT,  /* Dispatch_RepeatKey, for the newest key held */
    KP_WATCH_GHOST,   /* not sent: it leaves three keys on a rectangle's corners */
    KP_WATCH_ON_HELD, /* not sent: ON held since start-up or the off, until released */
} kp_watch_what_t;

typedef struct {
    uint32_t ms;       /* the kernel tick */
    uint8_t  row, col; /* 0-based matrix position; the ON slot for ON */
    uint8_t  what;     /* kp_watch_what_t */
} kp_watch_t;

void kp_repeat_press(kp_repeat_t *r, int row, int col);    /* a new key: track it */
void kp_repeat_release(kp_repeat_t *r, int row, int col);  /* stops if it's the tracked key */
/* Advance by dt_ms; true when a repeat is due (at most one per call). */
bool kp_repeat_tick(kp_repeat_t *r, uint32_t dt_ms);

#endif
