/**
 * @file    charger.h
 * @brief   The BQ25895 charger on I²C1 (0x6A, 100 kHz) and the USB-C CC
 *          sense on PC4/PC5. IC_GUIDE §2 and §10.
 *
 * Charger_Init runs the start-up rules in order (charge current, watchdog,
 * detection off, then the input limit). Charger_Poll, once a second from
 * the render loop, watches for a watchdog fault (re-running the rules),
 * follows the CC advertisement and reads the battery. Both run on the one
 * task; Charger_SaveAllowed reads only what the poll stored. The USB task
 * reports the link's state (Charger_SetUsbBus): a Default port's limit
 * follows enumeration and suspend.
 */

#ifndef CHARGER_H
#define CHARGER_H

#include <stdbool.h>
#include <stdint.h>
#include "charger_logic.h"

/** False if the charger didn't answer as a BQ25895. */
bool Charger_Init(void);

/** Call every few ms: does its work once a second. */
void Charger_Poll(void);

/** The poll's work now, whatever the time: for the check-ins while off. */
void Charger_Refresh(void);

/** IC_GUIDE §5 rule 7: false only when on battery below the warning. */
bool Charger_SaveAllowed(void);

/** Where the host has the USB link (usb.c): the input follows at once
 *  [IC_GUIDE §10 Firmware]. From any task. */
void Charger_SetUsbBus(usb_bus_t bus);

/** A USB source is attached, as of the last poll: VBUS good, or a CC
 *  pull-up (which stays when HIZ is on). False without the charger. */
bool Charger_UsbAttached(void);

/** IC_GUIDE §4 rule 2: enough power to start (or keep) the Pi. */
bool Charger_PiPowerOk(void);

#endif /* CHARGER_H */
