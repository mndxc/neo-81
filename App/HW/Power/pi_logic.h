/**
 * @file    pi_logic.h
 * @brief   The Pi Zero 2 W's power, as a state machine (pure, host-tested).
 *          IC_GUIDE §4 Firmware.
 *
 * PB0 (PI_EN) has three states: driven high (turn on), input (the Pi holds
 * its own enable through GPIO4 once booted; reading shows whether it is
 * on), driven low (force off). USART2 is open only while the Pi is on;
 * otherwise PA2/PA3 are analog, so no pin feeds an unpowered Pi.
 */

#ifndef PI_LOGIC_H
#define PI_LOGIC_H

#include <stdbool.h>
#include <stdint.h>

#define PI_BOOT_HOLD_MS    1000u  /* drive PB0 high this long, unless the Pi answers sooner [rule 3] */
#define PI_STOP_TIMEOUT_MS 30000u /* asked to shut down but still on: hung, force off [rule 4] */
#define PI_FORCE_LOW_MS    100u   /* how long PB0 is driven low to force off */

typedef enum { PI_OFF,
               PI_STARTING,
               PI_RUNNING,
               PI_STOPPING,
               PI_FORCING_OFF } pi_state_t;
typedef enum { PB0_INPUT,
               PB0_HIGH,
               PB0_LOW } pb0_mode_t;

typedef struct {
    pi_state_t state;
    uint32_t   in_state_ms;
} pi_t;

typedef struct {
    bool en_high;    /* PB0 reads high (only meaningful as an input) */
    bool heard;      /* the Pi sent something on the UART */
    bool power_ok;   /* enough to start: a cell at/above the warning, or a ≥ 1.5 A input limit [rule 2] */
    bool low_battery; /* a reading says the cell is below the warning, on battery [rule 7] */
    bool want_on;    /* the calculator asks for the Pi */
    bool want_off;   /* the calculator asks it off (or ship mode, DFU, low battery) */
} pi_inputs_t;

typedef struct {
    pb0_mode_t pb0;
    bool       uart_on;
    bool       send_shutdown; /* ask the Pi to halt, once, on entering PI_STOPPING */
} pi_outputs_t;

/** Boot [rule 1]: PB0 read as an input first. High: the Pi survived an MCU
 *  reset and holds itself: running, UART reopened. Low: off. */
void pi_boot(pi_t *pi, bool en_high);

/** Advance by dt_ms with these inputs; returns what to drive. */
pi_outputs_t pi_step(pi_t *pi, const pi_inputs_t *in, uint32_t dt_ms);

#endif /* PI_LOGIC_H */
