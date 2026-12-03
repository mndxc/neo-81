/**
 * @file    pi_logic.c
 * @brief   See pi_logic.h. Pure. Rules are IC_GUIDE §4 Firmware.
 */

#include "pi_logic.h"

static void go(pi_t *pi, pi_state_t s)
{
    pi->state       = s;
    pi->in_state_ms = 0;
}

void pi_boot(pi_t *pi, bool en_high)
{
    go(pi, en_high ? PI_RUNNING : PI_OFF);
}

pi_outputs_t pi_step(pi_t *pi, const pi_inputs_t *in, uint32_t dt_ms)
{
    pi_outputs_t out = {PB0_INPUT, false, false};
    pi->in_state_ms += dt_ms;

    switch (pi->state) {
    case PI_OFF:
        /* Only with enough power: a Pi boot peak on a weak supply would
         * pull SYS down [rule 2]. */
        if (in->want_on && !in->want_off && in->power_ok) go(pi, PI_STARTING);
        break;
    case PI_STARTING:
        /* PB0 high until the Pi answers or GPIO4 has had time to hold EN
         * [rule 3]; the UART is open from the start [rule 2]. */
        if (in->want_off || in->low_battery) go(pi, PI_FORCING_OFF);
        else if (in->heard || pi->in_state_ms >= PI_BOOT_HOLD_MS) go(pi, PI_RUNNING);
        break;
    case PI_RUNNING:
        if (!in->en_high) go(pi, PI_OFF); /* it halted by itself (sudo poweroff) */
        else if (in->want_off || in->low_battery) {
            go(pi, PI_STOPPING); /* low battery too [rule 7] */
            out.send_shutdown = true;
        }
        break;
    case PI_STOPPING:
        /* It drops GPIO4 when halted; PB0 then reads low [rule 4]. */
        if (!in->en_high) go(pi, PI_OFF);
        else if (pi->in_state_ms >= PI_STOP_TIMEOUT_MS) go(pi, PI_FORCING_OFF);
        break;
    case PI_FORCING_OFF:
        if (pi->in_state_ms >= PI_FORCE_LOW_MS && !in->en_high) go(pi, PI_OFF);
        break;
    }

    switch (pi->state) {
    case PI_STARTING: out.pb0 = PB0_HIGH; break;
    case PI_FORCING_OFF: out.pb0 = PB0_LOW; break;
    default: out.pb0 = PB0_INPUT; break;
    }
    out.uart_on = pi->state == PI_STARTING || pi->state == PI_RUNNING || pi->state == PI_STOPPING;
    return out;
}
