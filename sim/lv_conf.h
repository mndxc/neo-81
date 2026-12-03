/**
 * @file    lv_conf.h (simulator)
 * @brief   The device's LVGL configuration with the SDL window driver on.
 */
#include "../App/Display/lv_conf.h"

#undef  LV_USE_SDL
#define LV_USE_SDL              1
#define LV_SDL_INCLUDE_PATH     <SDL.h>
#define LV_SDL_RENDER_MODE      LV_DISPLAY_RENDER_MODE_DIRECT
#define LV_SDL_BUF_COUNT        1
#define LV_SDL_ACCELERATED      1
#define LV_SDL_FULLSCREEN       0
#define LV_SDL_DIRECT_EXIT      1
#define LV_SDL_MOUSEWHEEL_MODE  LV_SDL_MOUSEWHEEL_MODE_ENCODER

/* The device puts LVGL's heap in its D2 SRAM; on the desktop it is an ordinary array. */
#undef  LV_ATTRIBUTE_LARGE_RAM_ARRAY
#define LV_ATTRIBUTE_LARGE_RAM_ARRAY

/* LVGL objects hold pointers, which are twice as wide on a 64-bit PC, and the
 * SDL driver takes its frame buffer from the heap too: the device's 128 KB
 * is not enough here. */
#undef  LV_MEM_SIZE
#define LV_MEM_SIZE (512U * 1024U)
