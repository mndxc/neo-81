/**
 * @file    pi.h
 * @brief   The Pi Zero 2 W add-on: its power (PB0, PI_EN) and its UART
 *          (USART2 on PA2/PA3, 115200 8N1). IC_GUIDE §4.
 *
 * Pi_Poll runs pi_logic's state machine from the render task; the
 * calculator only asks (Pi_Request). Nothing in the calculator asks yet:
 * there is no Pi feature, and the Pi's side of the link isn't written.
 * The one message defined: the MCU sends "shutdown\n" to ask it to halt.
 */

#ifndef PI_H
#define PI_H

#include <stdbool.h>

/** Boot: PB0 read as an input first; a Pi that survived an MCU reset is
 *  left running and its UART reopened [IC_GUIDE §4 rule 1]. */
void Pi_Init(void);

/** Ask for the Pi on or off. Safe from any task. */
void Pi_Request(bool on);

/** Call every few ms (the render loop). */
void Pi_Poll(void);

/** True while the Pi is starting, running or shutting down. */
bool Pi_IsOn(void);

#endif /* PI_H */
