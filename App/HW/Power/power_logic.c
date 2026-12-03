/**
 * @file    power_logic.c
 * @brief   See power_logic.h. Pure.
 */

#include "power_logic.h"

void off_begin(off_state_t *st)
{
    st->stopped_s = 0;
}

off_action_t off_wake(off_state_t *st, bool on_pressed, bool timer)
{
    if (on_pressed) return OFF_RESUME;
    if (!timer) return OFF_STOP_AGAIN; /* KEY_POWER noise, or a bounce [IC_GUIDE §9 Gotchas] */
    st->stopped_s += OFF_CHECK_S;
    return st->stopped_s >= OFF_STANDBY_AFTER_S ? OFF_CHECK_THEN_STANDBY : OFF_CHECK_THEN_STOP;
}

bool apd_due(uint32_t idle_ms, bool program_running)
{
    return !program_running && idle_ms >= APD_MS;
}

boot_kind_t boot_kind(bool from_standby, bool timer, bool pin, bool on_low)
{
    return from_standby && timer && !pin && !on_low ? BOOT_TIMER_CHECK : BOOT_NORMAL;
}
