/* keypad.c — 10 × 5 matrix on the main board's front (PIN_PLAN "Keypad").
 *
 * Rows (KeyRow1–10) are open-drain outputs: released = high-Z, the one being
 * scanned = low. Columns (KeyCol1–5, PB10–PB14) are inputs with the internal
 * pull-up (30–50 kΩ, the figure IC_GUIDE §9 Limits uses for a matrix key).
 * Open drain so two keys in one column can't short a high row to a low one.
 * The ON key is read on PA0 (pull-up, low = pressed; ≈ 0.5 V through D2 when
 * pressed is normal) [IC_GUIDE §9 Gotchas, Firmware rule 1].
 */
#include "keypad.h"
#include "board.h"
#include "gpio.h"
#include "tick.h"
#include "console.h"

static const pin_t s_rows[KEYPAD_ROWS] = KEYPAD_ROW_PINS;
static const pin_t s_cols[KEYPAD_COLS] = KEYPAD_COL_PINS;
static bool s_ready;

void keypad_init(void)
{
    if (s_ready) return;
    for (int r = 0; r < KEYPAD_ROWS; r++)
        gpio_output(s_rows[r], true, GPIO_OD, GPIO_SPEED_LOW);      /* released */
    for (int c = 0; c < KEYPAD_COLS; c++)
        gpio_config(s_cols[c], GPIO_IN, GPIO_PP, GPIO_PULLUP, GPIO_SPEED_LOW);
    s_ready = true;
}

void keypad_scan_raw(uint8_t raw[KP_ROWS])
{
    keypad_init();
    for (int r = 0; r < KEYPAD_ROWS; r++) {
        gpio_write(s_rows[r], false);
        /* Settle: 40 kΩ pull-up into tens of pF of key track is ~µs. */
        delay_us(20);
        uint8_t m = 0;
        for (int c = 0; c < KEYPAD_COLS; c++)
            if (!gpio_read(s_cols[c])) m |= (uint8_t)(1u << c);
        raw[r] = m;
        gpio_write(s_rows[r], true);
    }
    /* Row 10 / Col 1 is the ON slot, unused in the matrix: replace it with PA0. */
    raw[KP_ON_ROW] &= (uint8_t)~(1u << KP_ON_COL);
    if (!gpio_read(PIN_KEY_POWER)) raw[KP_ON_ROW] |= (uint8_t)(1u << KP_ON_COL);
}

void keypad_run(void)
{
    kp_state_t st;
    kp_init(&st);
    uint8_t raw[KP_ROWS];
    uint32_t seen[KP_ROWS] = { 0 };
    int distinct = 0;
    con_puts("Keypad scan: press keys (49 matrix keys + ON). Any character on the console stops.\n");
    if (!gpio_read(PIN_KEY_POWER))
        con_puts("  note: PA0 (ON) reads low now; if no key is held, check D2 / KEY_POWER\n");
    for (;;) {
        keypad_scan_raw(raw);
        kp_event_t ev[8];
        int n = kp_update(&st, raw, ev, 8);
        for (int i = 0; i < n; i++) {
            int r = ev[i].row, c = ev[i].col;
            if (ev[i].pressed && !(seen[r] & (1u << c))) { seen[r] |= 1u << c; distinct++; }
            if (r == KP_ON_ROW && c == KP_ON_COL)
                con_printf("  %s ON (PA0)\n", ev[i].pressed ? "down" : "up  ");
            else
                con_printf("  %s R%dC%d  %-6s (KeyRow%d x KeyCol%d)  [%d/50 keys seen]\n",
                           ev[i].pressed ? "down" : "up  ", r + 1, c + 1, kp_label(r, c), r + 1, c + 1, distinct);
            if (ev[i].pressed && kp_ghost_risk(st.stable))
                con_puts("    (3+ keys held across two rows: a 4th 'ghost' key can show; matrix has no diodes)\n");
        }
        delay_ms(5);
        if (con_getc() >= 0) break;
    }
    con_printf("Keypad scan stopped: %d of 50 keys seen.\n", distinct);
    if (distinct < 50) {
        con_puts("  Not seen:");
        for (int r = 0; r < KP_ROWS; r++)
            for (int c = 0; c < KP_COLS; c++)
                if (!(seen[r] & (1u << c))) con_printf(" %s", kp_label(r, c));
        con_puts("\n");
    }
}
