/**
 * @file    charger.h
 * @brief   The BQ25895 charger on I²C1 (0x6A, 100 kHz) and the USB-C CC
 *          sense on PC4/PC5. IC_GUIDE §2 and §10.
 *
 * Charger_Init runs the start-up rules in order (charge current, watchdog,
 * detection off, then the input limit), then starts the charger task, the
 * only code that touches I²C1 from then on. The task polls once a second
 * and at once when the charger's INT line pulses (PB5): it watches for a
 * watchdog fault (re-running the rules), follows the CC advertisement and
 * reads the battery. Other tasks ask it (link changes, a refresh, a register
 * dump) and read what the poll stored. The USB task reports the link's
 * state (Charger_SetUsbBus): a Default port's limit follows enumeration
 * and suspend.
 */

#ifndef CHARGER_H
#define CHARGER_H

#include <stdbool.h>
#include <stdint.h>
#include "charger_logic.h"

/** False if the charger didn't answer as a BQ25895 (then no task starts,
 *  and every call below returns at once). From a task, before the other
 *  calls; again later only on a boot that goes straight back to Standby. */
bool Charger_Init(void);

/** The poll's work now, and wait for it: for the check-ins while off. */
void Charger_Refresh(void);

/** The INT line's falling edge (EXTI5, board_irq.c). */
void Charger_IntFromIsr(void);

/** IC_GUIDE §5 rule 7: false only when on battery below the warning. */
bool Charger_SaveAllowed(void);

/** The low-battery warning, as of the last poll (charger_battery_low). */
bool Charger_BatteryLow(void);

/** Where the host has the USB link (usb.c): the charger task writes the
 *  input limit next, well inside a suspend's 10 ms [IC_GUIDE §10 Firmware].
 *  From any task; doesn't wait. */
void Charger_SetUsbBus(usb_bus_t bus);

/** A USB source is attached, as of the last poll: VBUS good, or a CC
 *  pull-up (which stays when HIZ is on). False without the charger. */
bool Charger_UsbAttached(void);

/** What the charger knows, as of the last poll: for the console. */
typedef struct {
    bool            present, vbus_good, cell_seen, batv_known;
    cc_adv_t        adv;
    usb_bus_t       bus;
    charger_input_t input; /* as last written; iinlim_ma 0 = not yet */
    uint32_t        batv_mv;
} charger_status_t;
void Charger_GetStatus(charger_status_t *st);

/** Read n registers from first, for the console's dump (the charger task
 *  reads them; this waits). False on an I²C error or without the charger.
 *  Never REG0C: reading it clears the faults the poll watches for (a
 *  watchdog fault re-runs the start-up rules). */
bool Charger_ReadRegs(uint8_t first, uint8_t *out, uint8_t n);

/** IC_GUIDE §4 rule 2: enough power to start (or keep) the Pi. */
bool Charger_PiPowerOk(void);

#endif /* CHARGER_H */
