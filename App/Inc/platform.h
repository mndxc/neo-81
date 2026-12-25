/**
 * @file    platform.h
 * @brief   What the calculator needs from the hardware, and nothing else.
 *
 * The calculator code (App/Src) calls only these functions for anything
 * board- or OS-specific. Each target implements them once:
 *
 *   App/Src/platform_h743.c   the main board (STM32H743): FreeRTOS, internal RAM
 *   sim/platform_sim.c        desktop simulator: SDL, files
 *   App/Tests/platform_test.c host tests: plain memory, a token FIFO
 */

#ifndef PLATFORM_H
#define PLATFORM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "keypad_map.h"   /* Token_t */

/*---------------------------------------------------------------------------
 * Saved data
 *--------------------------------------------------------------------------*/

/** One region of non-volatile storage per kind of saved data. */
typedef enum {
    PLATFORM_STORE_STATE,      /* PersistBlock_t: variables, Y=, RANGE, MODE, STAT, matrices */
    PLATFORM_STORE_PROGRAMS,   /* the 37 program slots */
    PLATFORM_STORE_COUNT
} PlatformStore_t;

/** The region's contents, readable in place. Never-written storage reads 0xFF. */
const void *Platform_StoreRead(PlatformStore_t store);

/**
 * Replace the region's contents with len bytes (a multiple of 4). Erases
 * first, so a write cut off by power loss leaves a block that fails its
 * checksum. True if the data reads back intact.
 */
bool Platform_StoreWrite(PlatformStore_t store, const void *data, size_t len);

/*---------------------------------------------------------------------------
 * Tasks
 *--------------------------------------------------------------------------*/

/** Queue a key token for the calculator (keypad side). False if the queue is full. */
bool Platform_PostToken(Token_t token);

/**
 * Exclusive use of LVGL. On the device the render loop and the calculator
 * run in separate tasks; every lv_* call from the calculator side is made
 * between these two.
 */
void Platform_LvglLock(void);
void Platform_LvglUnlock(void);

/** Wait ms milliseconds. 0 yields, so a running program cannot starve the display or the keypad. */
void Platform_Delay(uint32_t ms);

/** 2nd+ON or APD, after the state is saved: turn off, and return when ON is
 *  pressed. On the main board a long off ends in Standby, from which ON is a
 *  cold boot instead (the saved state comes back, not the screen). */
void Platform_PowerOff(void);

/** Screen brightness, 0 (dimmest) to 9 (brightest): the main board's
 *  backlight. Called at start-up with the saved level, and on each step. */
void Platform_SetBrightness(uint8_t level);

/** Running on a battery that needs charging soon: show the warning. The
 *  platform keeps it from flickering around its threshold. */
bool Platform_BatteryLow(void);

/*---------------------------------------------------------------------------
 * Memory
 *--------------------------------------------------------------------------*/

/** The graph's pixel frames, each GRAPH_W × GRAPH_H RGB565 pixels. */
typedef enum {
    PLATFORM_FRAME_PLOT,    /* what the graph screen shows: the image and a cursor */
    PLATFORM_FRAME_IMAGE,   /* the graph: the plot and its drawings, no cursor */
    PLATFORM_FRAME_COUNT
} PlatformFrame_t;

uint16_t *Platform_GraphFrame(PlatformFrame_t frame);

/** Place a large, CPU-only variable in the device's fast core-coupled RAM
 *  (the H743's DTCM; zeroed at boot like .bss). */
#if defined(__arm__)
#define PLATFORM_FAST_RAM __attribute__((section(".dtcm")))
#else
#define PLATFORM_FAST_RAM
#endif

#endif /* PLATFORM_H */
