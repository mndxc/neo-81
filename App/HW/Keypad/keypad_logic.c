/* keypad_logic.c — see keypad_logic.h. Pure. */
#include <string.h>
#include "keypad_logic.h"
#include "keypad.h"

/* Key names by (KeyRow, KeyCol). Rows and columns are the net names of
 * hardware/h7b0-board/keypad.kicad_sch (switch values "R<r>C<c>"). The labels
 * are INFERRED, not taken from a schematic field: from each switch's position
 * in h7b0-board.kicad_pcb (row 1 at the top, column 1 at the left as seen
 * from the keys; the arrow cluster is R2C4 top, R3C4 left, R2C5 right, R3C5
 * bottom) matched to the TI-81 layout in App/HW/Keypad/keypad_map.c. The scan
 * prints the R/C name too, so a wrong label is easy to spot. The names are
 * key_names.c's, so the test can check s_ids against them. */
static const char *const s_labels[KP_ROWS][KP_COLS] = {
    {"Y=", "RANGE", "ZOOM", "TRACE", "GRAPH"},
    {"2nd", "INS", "DEL", "UP", "RIGHT"},
    {"ALPHA", "X|T", "MODE", "LEFT", "DOWN"},
    {"MATH", "MATRX", "PRGM", "VARS", "CLEAR"},
    {"x^-1", "SIN", "COS", "TAN", "^"},
    {"x^2", "EE", "(", ")", "/"},
    {"LOG", "7", "8", "9", "*"},
    {"LN", "4", "5", "6", "-"},
    {"STO", "1", "2", "3", "+"},
    {"ON", "0", ".", "(-)", "ENTER"},
};

void kp_init(kp_state_t *s) { memset(s, 0, sizeof *s); }

int kp_update(kp_state_t *s, const uint8_t raw[KP_ROWS], kp_event_t *ev, int max_ev)
{
    int n = 0;
    for (int r = 0; r < KP_ROWS; r++) {
        for (int c = 0; c < KP_COLS; c++) {
            bool now = (raw[r] >> c) & 1u;
            bool was = (s->stable[r] >> c) & 1u;
            if (now == was) {
                s->count[r][c] = 0;
                continue;
            }
            if (++s->count[r][c] < KP_DEBOUNCE_SCANS) continue;
            s->count[r][c] = 0;
            s->stable[r] ^= (uint8_t)(1u << c);
            if (n < max_ev) {
                ev[n].row     = (uint8_t)r;
                ev[n].col     = (uint8_t)c;
                ev[n].pressed = now;
                n++;
            }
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
    for (int r = 0; r < KP_ROWS; r++)
        n += __builtin_popcount(rows[r]);
    return n;
}

/* The same layout as s_labels, as TI-81 key IDs (keypad.h). */
static const uint8_t s_ids[KP_ROWS][KP_COLS] = {
    {ID_B5_A7, ID_B4_A7, ID_B3_A7, ID_B2_A7, ID_B1_A7},   /* Y= RANGE ZOOM TRACE GRAPH */
    {ID_B6_A7, ID_B7_A7, ID_B8_A7, ID_B4_A6, ID_B3_A6},   /* 2nd INS DEL UP RIGHT */
    {ID_B8_A1, ID_B8_A2, ID_B8_A3, ID_B2_A6, ID_B1_A6},   /* ALPHA X|T MODE LEFT DOWN */
    {ID_B7_A1, ID_B7_A2, ID_B7_A3, ID_B7_A4, ID_B7_A5},   /* MATH MATRX PRGM VARS CLEAR */
    {ID_B6_A1, ID_B6_A2, ID_B6_A3, ID_B6_A4, ID_B6_A5},   /* x^-1 SIN COS TAN ^ */
    {ID_B5_A1, ID_B5_A2, ID_B5_A3, ID_B5_A4, ID_B5_A5},   /* x^2 EE ( ) / */
    {ID_B4_A1, ID_B4_A2, ID_B4_A3, ID_B4_A4, ID_B4_A5},   /* LOG 7 8 9 * */
    {ID_B3_A1, ID_B3_A2, ID_B3_A3, ID_B3_A4, ID_B3_A5},   /* LN 4 5 6 - */
    {ID_B2_A1, ID_B2_A2, ID_B2_A3, ID_B2_A4, ID_B2_A5},   /* STO 1 2 3 + */
    {0, ID_B1_A2, ID_B1_A3, ID_B1_A4, ID_B1_A5},   /* ON 0 . (-) ENTER */
};

uint8_t kp_key_id(int row, int col)
{
    if (row < 0 || row >= KP_ROWS || col < 0 || col >= KP_COLS) return 0;
    return s_ids[row][col];
}

void kp_repeat_press(kp_repeat_t *r, int row, int col)
{
    r->active  = true;
    r->row     = (uint8_t)row;
    r->col     = (uint8_t)col;
    r->held_ms = 0;
    r->next_ms = KP_REPEAT_DELAY_MS;
}

void kp_repeat_release(kp_repeat_t *r, int row, int col)
{
    if (r->active && r->row == row && r->col == col) r->active = false;
}

bool kp_repeat_tick(kp_repeat_t *r, uint32_t dt_ms)
{
    if (!r->active) return false;
    r->held_ms += dt_ms;
    if (r->held_ms < r->next_ms) return false;
    r->next_ms += KP_REPEAT_RATE_MS;
    return true;
}
