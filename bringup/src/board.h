/*
 * board.h — Neo-81 main board rev 1 pin map for the bring-up firmware.
 *
 * Every pin here comes from hardware/h7b0-board/PIN_PLAN.md (the section is
 * named next to each group). Nothing else in bringup/ names a pin directly.
 */
#ifndef BOARD_H
#define BOARD_H

#include "stm32h7xx.h"

typedef struct {
    GPIO_TypeDef *port;
    uint8_t pin;
} pin_t;

#define PIN(p, n) ((pin_t){ GPIO##p, (n) })

/* ── Display, FMC NE1 (PIN_PLAN "Display (FMC, NE1)") ─────────────────────
 * D0–D3 PD14 PD15 PD0 PD1 · D4–D12 PE7–PE15 · D13–D15 PD8 PD9 PD10
 * CSX = FMC_NE1 PD7 · D/CX = FMC_A16 PD11 · WRX = FMC_NWE PD5 · RDX = FMC_NOE PD4
 * All FMC pins are AF12 (DS12110 Tables 13/14, checked 2026-12-02). */
#define LCD_FMC_PORTD_PINS  ((1u<<0)|(1u<<1)|(1u<<4)|(1u<<5)|(1u<<7)|(1u<<8)| \
                             (1u<<9)|(1u<<10)|(1u<<11)|(1u<<14)|(1u<<15))
#define LCD_FMC_PORTE_PINS  (0xFF80u)            /* PE7..PE15 */
#define LCD_FMC_AF          12u
#define PIN_LCD_RESX        PIN(D, 13)           /* GPIO; carrier R1 holds it high */
#define PIN_LCD_TE          PIN(D, 6)            /* input, EXTI6 */
#define PIN_BL_EN           PIN(D, 12)           /* AW9364 EN, pulse-count dimming */

/* 16-bit bank 1: A16 = HADDR bit 17, so command at 0x60000000, data at
 * 0x60020000 (PIN_PLAN "Display", IC_GUIDE §8 Circuit). */
#define LCD_CMD_ADDR        0x60000000u
#define LCD_DATA_ADDR       0x60020000u

/* ── External flash, QUADSPI bank 1 (PIN_PLAN "External flash") ─────────── */
#define PIN_QSPI_CLK        PIN(B, 2)            /* AF9 */
#define PIN_QSPI_NCS        PIN(B, 6)            /* AF10 (the odd one out) */
#define PIN_QSPI_IO0        PIN(C, 9)            /* AF9 */
#define PIN_QSPI_IO1        PIN(C, 10)           /* AF9 */
#define PIN_QSPI_IO2        PIN(E, 2)            /* AF9 */
#define PIN_QSPI_IO3        PIN(A, 1)            /* AF9 */

/* ── Keypad 10 × 5 (PIN_PLAN "Keypad") ─────────────────────────────────────
 * KeyRow1–6 PE0 PE1 PE3 PE4 PE5 PE6 · KeyRow7–10 PC1 PC6 PC7 PC8 (drive)
 * KeyCol1–5 PB10–PB14 (sense) · KEY_POWER (ON) PA0 through D2.
 * KeyRow7 is on PC1, not PC13 (ES0392 2.2.30). */
#define KEYPAD_ROWS 10
#define KEYPAD_COLS 5
#define KEYPAD_ROW_PINS { PIN(E,0), PIN(E,1), PIN(E,3), PIN(E,4), PIN(E,5), \
                          PIN(E,6), PIN(C,1), PIN(C,6), PIN(C,7), PIN(C,8) }
#define KEYPAD_COL_PINS { PIN(B,10), PIN(B,11), PIN(B,12), PIN(B,13), PIN(B,14) }
#define PIN_KEY_POWER       PIN(A, 0)

/* ── Power, USB, debug (PIN_PLAN "Power, USB, debug, clocks") ──────────── */
#define PIN_USB_DM          PIN(A, 11)           /* OTG_FS, AF10 */
#define PIN_USB_DP          PIN(A, 12)           /* OTG_FS, AF10 */
#define PIN_I2C1_SCL        PIN(B, 8)            /* AF4, BQ25895 */
#define PIN_I2C1_SDA        PIN(B, 9)            /* AF4 */
#define PIN_BQ_INT          PIN(B, 5)            /* EXTI5, R6 pull-up */
#define PIN_BQ_OTG          PIN(B, 7)            /* keep LOW: charger boost unused */
#define PIN_PI_EN           PIN(B, 0)            /* Pi 5 V boost enable */
#define PIN_PI_TX           PIN(A, 2)            /* USART2 to the Pi */
#define PIN_PI_RX           PIN(A, 3)
#define PIN_CC1_ADC         PIN(C, 4)
#define PIN_CC2_ADC         PIN(C, 5)
#define PIN_VBAT_SENSE      PIN(C, 0)
#define PIN_DBG_TX          PIN(A, 9)            /* USART1 console on J6 pin 6, AF7 */
#define PIN_DBG_RX          PIN(A, 10)           /* J6 pin 7 */

#define BQ25895_I2C_ADDR    0x6Au                /* IC_GUIDE §2 Role */

/* ── Pins with nothing on them (PIN_PLAN "Spare GPIO") ─────────────────────
 * No-connects PA4 PA5 PA6 PA8 PB15 PC2_C PC3_C PD3, PC13 (deliberately
 * unused), and the J7 header spares PA7 PA15 PB1 PB4 PC11 PC12 PD2.
 * All stay in analog mode. Bit masks per port: */
#define UNUSED_PORTA ((1u<<4)|(1u<<5)|(1u<<6)|(1u<<7)|(1u<<8)|(1u<<15))
#define UNUSED_PORTB ((1u<<1)|(1u<<4)|(1u<<15))
#define UNUSED_PORTC ((1u<<2)|(1u<<3)|(1u<<11)|(1u<<12)|(1u<<13))
#define UNUSED_PORTD ((1u<<2)|(1u<<3))

#endif /* BOARD_H */
