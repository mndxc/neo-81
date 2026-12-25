/**
 * @file    keypad_scan.c
 * @brief   See keypad_scan.h.
 *
 * Rows KEY_ROW1–10 are open-drain outputs, released (high-Z) except the one
 * being scanned (low); open drain so two keys in one column can't short a
 * high row to a low one. Columns KEY_COL1–5 are inputs with pull-ups. The
 * .ioc sets all of this (and arms the columns' and PA0's EXTI lines for the
 * low-power off; their interrupts stay disabled while running). Debounce,
 * key IDs, ghost check and repeat timing are keypad_logic.c, host-tested.
 */

#include "keypad_scan.h"
#include "app_common.h"
#include "app_init.h"
#include "board_boot.h"
#include "cmsis_os2.h"
#include "key_names.h"
#include "keypad_logic.h"
#include "main.h"
#include "power.h"

#define SCAN_MS   5u
#define SETTLE_US 20u /* a ≈ 40 kΩ pull-up into tens of pF of key track: a few µs */

#define WATCH_QUEUE_LEN 32u /* the USB task drains it every 20 ms at most */

static volatile bool      s_on_disarm;
static volatile bool      s_watching;
static osMessageQueueId_t s_watch_q;

typedef struct {
    GPIO_TypeDef *port;
    uint16_t      pin;
} pin_t;

static const pin_t s_rows[KP_ROWS] = {
    {KEY_ROW1_GPIO_Port, KEY_ROW1_Pin},
    {KEY_ROW2_GPIO_Port, KEY_ROW2_Pin},
    {KEY_ROW3_GPIO_Port, KEY_ROW3_Pin},
    {KEY_ROW4_GPIO_Port, KEY_ROW4_Pin},
    {KEY_ROW5_GPIO_Port, KEY_ROW5_Pin},
    {KEY_ROW6_GPIO_Port, KEY_ROW6_Pin},
    {KEY_ROW7_GPIO_Port, KEY_ROW7_Pin},
    {KEY_ROW8_GPIO_Port, KEY_ROW8_Pin},
    {KEY_ROW9_GPIO_Port, KEY_ROW9_Pin},
    {KEY_ROW10_GPIO_Port, KEY_ROW10_Pin},
};

static const pin_t s_cols[KP_COLS] = {
    {KEY_COL1_GPIO_Port, KEY_COL1_Pin},
    {KEY_COL2_GPIO_Port, KEY_COL2_Pin},
    {KEY_COL3_GPIO_Port, KEY_COL3_Pin},
    {KEY_COL4_GPIO_Port, KEY_COL4_Pin},
    {KEY_COL5_GPIO_Port, KEY_COL5_Pin},
};

static bool on_down(void)
{
    /* Low = pressed; ≈ 0.5 V through D2 while pressed is normal [IC_GUIDE §9]. */
    return HAL_GPIO_ReadPin(KEY_POWER_GPIO_Port, KEY_POWER_Pin) == GPIO_PIN_RESET;
}

static void scan(uint8_t raw[KP_ROWS])
{
    for (int r = 0; r < KP_ROWS; r++) {
        HAL_GPIO_WritePin(s_rows[r].port, s_rows[r].pin, GPIO_PIN_RESET);
        Board_DelayUs(SETTLE_US);
        uint8_t m = 0;
        for (int c = 0; c < KP_COLS; c++)
            if (HAL_GPIO_ReadPin(s_cols[c].port, s_cols[c].pin) == GPIO_PIN_RESET) m |= (uint8_t)(1u << c);
        raw[r] = m;
        HAL_GPIO_WritePin(s_rows[r].port, s_rows[r].pin, GPIO_PIN_SET);
    }
    /* The ON slot (row 10, column 1) is empty in the matrix: PA0 goes there. */
    raw[KP_ON_ROW] &= (uint8_t)~(1u << KP_ON_COL);
    if (on_down()) raw[KP_ON_ROW] |= (uint8_t)(1u << KP_ON_COL);
}

/* keys watch: what the scan did with a key, beside the call that hands it
 * on, so the console sees exactly what the calculator gets. Never blocks;
 * a full queue drops the note. */
static void note(kp_watch_what_t what, uint8_t row, uint8_t col)
{
    if (!s_watching) return;
    const kp_watch_t w = {.ms = osKernelGetTickCount(), .row = row, .col = col, .what = (uint8_t)what};
    (void)osMessageQueuePut(s_watch_q, &w, 0, 0);
}

static void on_event(const kp_state_t *st, kp_repeat_t *rep, const kp_event_t *e, bool *on_armed)
{
    bool is_on = e->row == KP_ON_ROW && e->col == KP_ON_COL;
    if (!e->pressed) {
        if (is_on) *on_armed = true;
        kp_repeat_release(rep, e->row, e->col);
        return;
    }
    if (is_on) {
        /* ON held through boot (it is the power key) isn't a key press
         * until it has been let go once [IC_GUIDE §9 Firmware rule 2]. */
        note(*on_armed ? KP_WATCH_PRESS : KP_WATCH_ON_HELD, e->row, e->col);
        if (*on_armed) Calc_PressOn();
        return;
    }
    /* No diodes: three keys held across two rows make a fourth corner read
     * as closed. A press that leaves such a pattern may be that phantom. */
    if (kp_ghost_risk(st->stable)) {
        note(KP_WATCH_GHOST, e->row, e->col);
        return;
    }
    note(KP_WATCH_PRESS, e->row, e->col);
    Dispatch_HardwareKey(kp_key_id(e->row, e->col));
    kp_repeat_press(rep, e->row, e->col);
}

static const char *volatile s_keys; /* a script waiting to run, or NULL */

/* Not while an off is pending: the calculator is busy until ON wakes it, and
 * the off waits for the USB task, which waits for this script to end. */
static void wait_calc_idle(void)
{
    for (uint32_t t = 0; !App_CalcIdle() && !Power_OffPending() && t < 1000u; t += SCAN_MS)
        osDelay(SCAN_MS);
}

void Keypad_RunKeys(const char *keys) { s_keys = keys; }
bool Keypad_KeysDone(void) { return s_keys == NULL; }

void Keypad_Watch(bool on)
{
    kp_watch_t stale;
    if (on) /* none left over from an earlier watch */
        while (Keypad_NextWatched(&stale)) {}
    s_watching = on && s_watch_q != NULL;
}

bool Keypad_NextWatched(kp_watch_t *w)
{
    return s_watch_q != NULL && osMessageQueueGet(s_watch_q, w, NULL, 0) == osOK;
}

void Keypad_IgnoreOnUntilReleased(void)
{
    s_on_disarm = true;
}

void Keypad_Task(void *argument)
{
    (void)argument;
    kp_state_t  st;
    kp_repeat_t rep      = {0};
    bool        on_armed = !on_down();
    kp_init(&st);
    s_watch_q = osMessageQueueNew(WATCH_QUEUE_LEN, sizeof(kp_watch_t), NULL);

    for (;;) {
        uint8_t    raw[KP_ROWS];
        kp_event_t ev[8];
        scan(raw);
        int n = kp_update(&st, raw, ev, 8);
        if (s_on_disarm) {
            s_on_disarm = false;
            on_armed    = false;
        }
        for (int i = 0; i < n; i++)
            on_event(&st, &rep, &ev[i], &on_armed);
        if (kp_repeat_tick(&rep, SCAN_MS)) {
            note(KP_WATCH_REPEAT, rep.row, rep.col);
            Dispatch_RepeatKey();
        }
        if (s_keys != NULL) { /* the hardware keys wait meanwhile */
            (void)KeyNames_PressAll(s_keys, wait_calc_idle);
            s_keys = NULL;
        }
        osDelay(SCAN_MS);
    }
}
