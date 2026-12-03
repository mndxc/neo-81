/**
 * @file    charger_logic.c
 * @brief   See charger_logic.h. Pure.
 */

#include "charger_logic.h"
#include "bq25895_regs.h"

static cc_adv_t decode_one(uint32_t mv)
{
    if (mv < CC_ATTACH_MV) return CC_NONE;
    if (mv < CC_1A5_MV) return CC_DEFAULT;
    if (mv < CC_3A0_MV) return CC_1A5;
    return CC_3A0;
}

cc_adv_t cc_decode(uint32_t cc1_mv, uint32_t cc2_mv)
{
    /* Only one CC pin carries Rp (the cable's orientation); the other reads
     * ≈ 0. Take the higher. */
    return decode_one(cc1_mv > cc2_mv ? cc1_mv : cc2_mv);
}

uint32_t charger_input_limit_ma(cc_adv_t adv)
{
    switch (adv) {
    case CC_3A0: return 3000u; /* R4 caps the hardware at 2.67 A worst case */
    case CC_1A5: return 1500u;
    default: return 100u;      /* Default port, or VBUS with no CC (a legacy cable's Rp is Default) */
    }
}

uint8_t bq_r00_iinlim(uint8_t r00, uint32_t ma)
{
    if (ma < 100u) ma = 100u;
    uint32_t code = (ma - 100u) / 50u;
    if (code > BQ_R00_IINLIM_MASK) code = BQ_R00_IINLIM_MASK;
    return (uint8_t)((r00 & (uint8_t)~BQ_R00_IINLIM_MASK) | code);
}

uint32_t adc16_to_mv(uint32_t raw, uint32_t vdda_mv)
{
    return (uint32_t)(((uint64_t)raw * vdda_mv + 32767u) / 65535u);
}

bool charger_save_allowed(bool vbus_good, bool batv_known, uint32_t batv_mv)
{
    return vbus_good || !batv_known || batv_mv >= CHARGER_LOW_BATTERY_MV;
}

bool charger_pi_power_ok(bool vbus_good, uint32_t iinlim_ma, bool batv_known, uint32_t batv_mv)
{
    if (vbus_good && iinlim_ma >= 1500u) return true;
    return !vbus_good && batv_known && batv_mv >= CHARGER_LOW_BATTERY_MV;
}
