/**
 * @file    console.h
 * @brief   The USB serial console: line editing and the commands (pure,
 *          host-tested). What each command does on the board is a hook
 *          (console_board.c).
 *
 * Commands: help; info (board, power, USB); bq (the charger's registers);
 * keys NAME... (press keys by their printed names, as the simulator's
 * --keys does: "keys 2nd x^2 2 ENTER"); keys watch (print each key the
 * keypad scan sends the calculator, until any input); lcd [pattern|redraw|cpu|dma] (the
 * display's state, a test pattern through the whole drawing path, and the
 * MDMA on or off, for first light); dfu (save, then restart into the ROM
 * USB bootloader, as dfu-util -e does).
 */

#ifndef CONSOLE_H
#define CONSOLE_H

#include <stdbool.h>
#include <stddef.h>
#include "keypad_logic.h"

typedef enum {
    CONSOLE_LCD_STATUS,  /* lcd */
    CONSOLE_LCD_PATTERN, /* lcd pattern: the test pattern (lcd_pattern_px) */
    CONSOLE_LCD_REDRAW,  /* lcd redraw: the calculator's screen again, all of it */
    CONSOLE_LCD_CPU,     /* lcd cpu: strips by CPU writes, the MDMA unused */
    CONSOLE_LCD_DMA,     /* lcd dma: strips by MDMA again */
} console_lcd_t;

typedef struct {
    void (*write)(const char *s, size_t n); /* to the host */
    void (*info)(void);
    void (*bq)(void);
    void (*keys)(const char *keys);          /* every name already checked */
    void (*watch)(bool on);                  /* keys watch: start, or stop on input */
    void (*lcd)(console_lcd_t what);
    void (*dfu)(void);                       /* restart into the ROM bootloader */
} console_hooks_t;

#define CONSOLE_LINE_MAX 160u

/** Set the hooks; the console then waits for input (no prompt until then). */
void Console_Init(const console_hooks_t *hooks);

/** Bytes from the host: echoed, edited (backspace), run at CR or LF. */
void Console_Input(const char *buf, size_t n);

/** Formatted output, for the hooks. Lines end in "\r\n". */
void Console_Printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

/** One key from the keypad scan, printed while keys watch runs (else
 *  nothing): time, matrix position (R1C1 top left), name, TI-81 key ID. */
void Console_KeyEvent(const kp_watch_t *k);

/** The names in keys that aren't keys: NULL if all are, else the first. */
const char *Console_BadKey(const char *keys);

#endif /* CONSOLE_H */
