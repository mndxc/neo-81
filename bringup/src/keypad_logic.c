/* keypad_logic.c — see keypad_logic.h. Pure. */
#include <string.h>
#include "keypad_logic.h"

/* Key names by (KeyRow, KeyCol). Rows and columns are the net names of
 * hardware/h7b0-board/keypad.kicad_sch (switch values "R<r>C<c>"). The labels
 * are INFERRED, not taken from a schematic field: from each switch's position
 * in h7b0-board.kicad_pcb (row 1 at the top, column 1 at the left as seen
 * from the keys; the arrow cluster is R2C4 top, R3C4 left, R2C5 right, R3C5
 * bottom) matched to the TI-81 layout in App/HW/Keypad/keypad_map.c. The scan
 * prints the R/C name too, so a wrong label is easy to spot. */
static const char *const s_labels[KP_ROWS][KP_COLS] = {
    { "Y=",    "RANGE", "ZOOM", "TRACE", "GRAPH" },
    { "2nd",   "INS",   "DEL",  "UP",    "RIGHT" },
    { "ALPHA", "X|T",   "MODE", "LEFT",  "DOWN"  },
    { "MATH",  "MATRX", "PRGM", "VARS",  "CLEAR" },
    { "X^-1",  "SIN",   "COS",  "TAN",   "^"     },
    { "X^2",   "EE",    "(",    ")",     "/"     },
    { "LOG",   "7",     "8",    "9",     "*"     },
    { "LN",    "4",     "5",    "6",     "-"     },
    { "STO",   "1",     "2",    "3",     "+"     },
    { "ON",    "0",     ".",    "(-)",   "ENTER" },
};

void kp_init(kp_state_t *s) { memset(s, 0, sizeof *s); }

int kp_update(kp_state_t *s, const uint8_t raw[KP_ROWS], kp_event_t *ev, int max_ev)
{
    int n = 0;
    for (int r = 0; r < KP_ROWS; r++) {
        for (int c = 0; c < KP_COLS; c++) {
            bool now = (raw[r] >> c) & 1u;
            bool was = (s->stable[r] >> c) & 1u;
            if (now == was) { s->count[r][c] = 0; continue; }
            if (++s->count[r][c] < KP_DEBOUNCE_SCANS) continue;
            s->count[r][c] = 0;
            s->stable[r] ^= (uint8_t)(1u << c);
            if (n < max_ev) { ev[n].row = (uint8_t)r; ev[n].col = (uint8_t)c; ev[n].pressed = now; n++; }
        }
    }
    return n;
}

const char *kp_label(int row, int col)
{
    if (row < 0 || row >= KP_ROWS || col < 0 || col >= KP_COLS) return "?";
    return s_labels[row][col];
}

bool kp_ghost_risk(const uint8_t rows[KP_ROWS])
{
    /* Two matrix rows sharing two or more closed columns form a rectangle.
     * The ON key isn't in the matrix, so it's left out. */
    for (int a = 0; a < KP_ROWS; a++) {
        for (int b = a + 1; b < KP_ROWS; b++) {
            uint8_t ra = rows[a], rb = rows[b];
            if (a == KP_ON_ROW) ra &= (uint8_t)~(1u << KP_ON_COL);
            if (b == KP_ON_ROW) rb &= (uint8_t)~(1u << KP_ON_COL);
            uint8_t shared = (uint8_t)(ra & rb);
            if (shared && (ra != shared || rb != shared)) return true;   /* 3 corners */
            if (__builtin_popcount(shared) >= 2) return true;            /* 4 corners */
        }
    }
    return false;
}

int kp_count_pressed(const uint8_t rows[KP_ROWS])
{
    int n = 0;
    for (int r = 0; r < KP_ROWS; r++) n += __builtin_popcount(rows[r]);
    return n;
}
