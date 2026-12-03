/**
 * @file    lv_conf.h (host tests)
 * @brief   The device's LVGL configuration, for a headless display on a PC.
 */
#include "../../Display/lv_conf.h"

/* The device puts LVGL's heap in its D2 SRAM; here it is an ordinary array. */
#undef  LV_ATTRIBUTE_LARGE_RAM_ARRAY
#define LV_ATTRIBUTE_LARGE_RAM_ARRAY

/* A failed LVGL assertion fails the test instead of spinning forever. */
#include <stdlib.h>
#undef  LV_ASSERT_HANDLER
#define LV_ASSERT_HANDLER abort();

/* LVGL objects hold pointers, which are twice as wide on a 64-bit PC: the
 * device's 128 KB heap is not enough here. */
#undef  LV_MEM_SIZE
#define LV_MEM_SIZE (512U * 1024U)
