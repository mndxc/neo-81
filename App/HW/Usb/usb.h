/**
 * @file    usb.h
 * @brief   USB device on OTG_FS: a serial port for the console, and the
 *          link state the charger's input limit follows. IC_GUIDE §10.
 *
 * Its own task runs TinyUSB. The board connects (D+ pull-up) only while a
 * source is attached, and never during the off: the host then sees an
 * unplug, and a Default port's limit drops back to 100 mA.
 */

#ifndef USB_H
#define USB_H

#include <stdbool.h>

/** Start the USB task. After the charger: it reads whether a source is
 *  attached. Not on a boot that is only the off's charger check. */
void Usb_Init(void);

/** Before the off: disconnect from the host and wait until done. */
void Usb_Detach(void);

/** After the off: connect again if a source is attached. */
void Usb_Attach(void);

#endif /* USB_H */
