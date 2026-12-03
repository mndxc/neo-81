/**
 * @file    keypad.h
 * @brief   TI-81 key IDs and the key definition structure.
 *
 * The IDs number the original TI-81's 7 × 8 matrix (B row, A column); the
 * calculator, the simulator and the tests all speak them. The main board's
 * own 10 × 5 matrix is translated to these IDs by its scan driver.
 * IDs marked UNUSED are unpopulated positions on the TI-81's matrix.
 */

#ifndef KEYPAD_H
#define KEYPAD_H

#include <stdint.h>

/*---------------------------------------------------------------------------
 * Key structure
 *--------------------------------------------------------------------------*/

/**
 * @brief Defines the three token layers for a single physical key.
 *
 * Each key on the TI-81 has up to three functions depending on the
 * current input mode (normal, 2nd, alpha).
 */
typedef struct {
    uint32_t normal; /* Primary function */
    uint32_t second; /* 2nd function (yellow label) */
    uint8_t  alpha;  /* Alpha function (letter) */
} KeyDefinition_t;

/*---------------------------------------------------------------------------
 * Hardware key IDs
 *--------------------------------------------------------------------------*/

/**
 * @brief Electrical matrix positions — not the physical key layout.
 *
 * Named as B(row)_A(column) matching the matrix wiring.
 * IDs start at 1 since ID 0 is reserved for "no key pressed".
 */
enum {
    ID_B1_A2 = 1,  /* 0          */
    ID_B1_A3,      /* .          */
    ID_B1_A4,      /* (-)        */
    ID_B1_A5,      /* ENTER      */
    ID_B1_A6,      /* Down arrow */
    ID_B1_A7,      /* GRAPH      */

    ID_B2_A1,      /* STO        */
    ID_B2_A2,      /* 1          */
    ID_B2_A3,      /* 2          */
    ID_B2_A4,      /* 3          */
    ID_B2_A5,      /* +          */
    ID_B2_A6,      /* Left arrow */
    ID_B2_A7,      /* TRACE      */

    ID_B3_A1,      /* LN         */
    ID_B3_A2,      /* 4          */
    ID_B3_A3,      /* 5          */
    ID_B3_A4,      /* 6          */
    ID_B3_A5,      /* -          */
    ID_B3_A6,      /* Right arrow*/
    ID_B3_A7,      /* ZOOM       */

    ID_B4_A1,      /* LOG        */
    ID_B4_A2,      /* 7          */
    ID_B4_A3,      /* 8          */
    ID_B4_A4,      /* 9          */
    ID_B4_A5,      /* *          */
    ID_B4_A6,      /* Up arrow   */
    ID_B4_A7,      /* RANGE      */

    ID_B5_A1,      /* x squared  */
    ID_B5_A2,      /* EE         */
    ID_B5_A3,      /* (          */
    ID_B5_A4,      /* )          */
    ID_B5_A5,      /* /          */
    ID_B5_A6,      /* UNUSED     */
    ID_B5_A7,      /* Y=         */

    ID_B6_A1,      /* x^-1       */
    ID_B6_A2,      /* SIN        */
    ID_B6_A3,      /* COS        */
    ID_B6_A4,      /* TAN        */
    ID_B6_A5,      /* ^          */
    ID_B6_A6,      /* UNUSED     */
    ID_B6_A7,      /* 2nd        */

    ID_B7_A1,      /* MATH       */
    ID_B7_A2,      /* MATRIX     */
    ID_B7_A3,      /* PRGM       */
    ID_B7_A4,      /* VARS       */
    ID_B7_A5,      /* CLEAR      */
    ID_B7_A6,      /* UNUSED     */
    ID_B7_A7,      /* INS        */

    ID_B8_A1,      /* ALPHA      */
    ID_B8_A2,      /* X|T        */
    ID_B8_A3,      /* MODE       */
    ID_B8_A4,      /* UNUSED     */
    ID_B8_A5,      /* UNUSED     */
    ID_B8_A6,      /* UNUSED     */
    ID_B8_A7,      /* DEL        */

    KEYPAD_KEY_COUNT
};

#endif /* KEYPAD_H */