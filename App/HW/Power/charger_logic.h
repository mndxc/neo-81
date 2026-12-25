/**
 * @file    charger_logic.h
 * @brief   Charger decisions (pure, host-tested): what the USB-C CC pins
 *          advertise, the input that allows with the USB link's state,
 *          the IINLIM register value, and when saving is allowed.
 *          IC_GUIDE §2, §5, §10.
 */

#ifndef CHARGER_LOGIC_H
#define CHARGER_LOGIC_H

#include <stdbool.h>
#include <stdint.h>

/* CC voltage across our 5.1 kΩ Rd [IC_GUIDE §10 Firmware; USB-C T4-36]. */
#define CC_ATTACH_MV 276u  /* below: nothing on this pin */
#define CC_1A5_MV    660u  /* Default below, 1.5 A from here */
#define CC_3A0_MV    1230u /* 3.0 A from here */

typedef enum { CC_NONE,
               CC_DEFAULT,
               CC_1A5,
               CC_3A0 } cc_adv_t;

/** The source's advertisement from the two CC pins (the one that isn't ≈ 0). */
cc_adv_t cc_decode(uint32_t cc1_mv, uint32_t cc2_mv);

/** Where the host has our USB link (usb.c). Detached is "unconfigured":
 *  both mean the host hasn't granted the 500 mA. */
typedef enum { USB_BUS_UNCONFIGURED,
               USB_BUS_CONFIGURED,
               USB_BUS_SUSPENDED } usb_bus_t;

/** What the charger may take from VBUS: IINLIM, or nothing (EN_HIZ). */
typedef struct {
    uint32_t iinlim_ma;
    bool     hiz;
} charger_input_t;

/**
 * The input for an advertisement and the USB link [IC_GUIDE §10 Firmware;
 * USB2 §7.2.1, §7.2.3; USB-C §4.6.1.1]. 1.5 A and 3 A: that much, whatever
 * the link. Default (a computer port; also no CC, a non-compliant cable):
 * 100 mA until the host configures us, then 500 mA (the bMaxPower we ask
 * for); in suspend nothing (HIZ, ≤ 2.5 mA), but only with a cell seen: with
 * no cell HIZ would cut the board's only power, so it stays at 100 mA, a
 * bench-only breach (TECHNICAL "USB"). HIZ needs a Default advertisement: with
 * CC gone (unplugged) the input is never left off.
 */
charger_input_t charger_input(cc_adv_t adv, usb_bus_t bus, bool cell_seen);

/** A cell is fitted: once the board has run with no VBUS since power-on,
 *  it was running on one. With VBUS in, a reading can't tell (the charger
 *  holds BAT up with or without a cell). */
bool charger_cell_seen(bool seen, bool vbus_read, bool vbus_good);

/** REG00 with IINLIM set to ma (50 mA steps from 100, max 3250); EN_HIZ and
 *  EN_ILIM kept. */
uint8_t bq_r00_iinlim(uint8_t r00, uint32_t ma);

/** ADC reading (16-bit) to mV against VDDA. VREFINT is on ADC3 only on the
 *  H743, so VDDA is +3V3's nominal 3150 mV (3007–3298 worst case): ±4.7 %,
 *  inside the CC thresholds' ±47 / ±65 mV margins. */
#define CHARGER_VDDA_MV 3150u
uint32_t adc16_to_mv(uint32_t raw, uint32_t vdda_mv);

/** IC_GUIDE §5 rule 7: no flash erase or program below the low-battery
 *  warning (~3.6 V) unless USB is in. Without a battery reading yet, saving
 *  is allowed (the warning is far above the flash's 2.7 V floor). */
#define CHARGER_LOW_BATTERY_MV 3600u
bool charger_save_allowed(bool vbus_good, bool batv_known, uint32_t batv_mv);

/** The on-screen low-battery warning: comes on below the threshold where
 *  saving stops and stays until the cell is CHARGER_LOW_CLEAR_MV or USB is
 *  in, so a reading that moves with the load doesn't make it flicker. was =
 *  the last result. */
#define CHARGER_LOW_CLEAR_MV 3700u
bool charger_battery_low(bool was, bool vbus_good, bool batv_known, uint32_t batv_mv);

/** IC_GUIDE §4 rule 2: the Pi may start only with an input limit of 1.5 A
 *  or more, or on a cell at or above the warning. With USB in at a lower
 *  limit the battery reading can't show a cell is there, so: no. */
bool charger_pi_power_ok(bool vbus_good, uint32_t iinlim_ma, bool batv_known, uint32_t batv_mv);

#endif /* CHARGER_LOGIC_H */
