/**
 * @file    main.c (simulator)
 * @brief   The Neo-81 calculator on the desktop: the firmware's UI and
 *          engine, unchanged, in an SDL window.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "lvgl.h"
#include "app_common.h"       /* Dispatch_Token */
#include "mode_dispatcher.h"  /* App_UiInit */
#include "sim_keys.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <unistd.h>   /* chdir */

/* In the browser, saved data lives in /save, an IndexedDB-backed folder:
 * mount it and load what an earlier visit saved (platform_sim.c writes it
 * back after each save). Waits, through ASYNCIFY, until it has loaded. */
// clang-format off: JavaScript
EM_ASYNC_JS(void, web_load_saves, (void), {
    FS.mkdir("/save");
    FS.mount(IDBFS, {}, "/save");
    await new Promise(done => FS.syncfs(true, err => {
        if (err) console.warn("could not load saved memory", err);
        done();
    }));
});
// clang-format on
#endif

bool PlatformSim_PopToken(Token_t *out);

/* Keys reach the calculator through an SDL event watch, so LVGL's own SDL
 * driver still sees (and handles) every window event. */
static int on_event(void *user, SDL_Event *e)
{
    (void)user;
    SimKeys_Handle(e);
    return 0;
}

/* Headless runs use a virtual clock that only run_for() advances, so a
 * screenshot never depends on how fast the machine is (the cursor blink
 * is timed): CI compares them pixel for pixel. */
static bool     s_virtual_clock;
static uint32_t s_virtual_ms;

static uint32_t tick_ms(void) { return s_virtual_clock ? s_virtual_ms : SDL_GetTicks(); }

/* Run the calculator and LVGL for ms milliseconds. */
static void run_for(uint32_t ms)
{
    uint32_t end = tick_ms() + ms;
    while ((int32_t)(tick_ms() - end) < 0) {
        Token_t token;
        while (PlatformSim_PopToken(&token))
            Dispatch_Token(token);
        lv_timer_handler();
        if (s_virtual_clock) s_virtual_ms += 5;
        else SDL_Delay(5);
    }
}

/* Save the 320×240 RGB565 frame LVGL last drew as a 24-bit BMP. */
static bool save_frame(lv_display_t *display, const char *path)
{
    lv_draw_buf_t *buf = lv_display_get_buf_active(display);
    if (buf == NULL) return false;
    const int    w = 320, h = 240;
    SDL_Surface *out = SDL_CreateRGBSurfaceWithFormat(0, w, h, 24, SDL_PIXELFORMAT_RGB24);
    if (out == NULL) return false;
    for (int y = 0; y < h; y++) {
        const uint16_t *src = (const uint16_t *)(buf->data + (size_t)y * buf->header.stride);
        uint8_t        *dst = (uint8_t *)out->pixels + (size_t)y * (size_t)out->pitch;
        for (int x = 0; x < w; x++) {
            uint16_t c     = src[x];
            dst[3 * x + 0] = (uint8_t)(((c >> 11) & 0x1F) * 255 / 31);
            dst[3 * x + 1] = (uint8_t)(((c >> 5) & 0x3F) * 255 / 63);
            dst[3 * x + 2] = (uint8_t)((c & 0x1F) * 255 / 31);
        }
    }
    bool ok = SDL_SaveBMP(out, path) == 0;
    SDL_FreeSurface(out);
    return ok;
}

/* --headless: a display with no window, for CI. LVGL draws into frame[]
 * exactly as it draws into the SDL window's buffer. */
static void headless_flush(lv_display_t *display, const lv_area_t *area, uint8_t *px)
{
    (void)area;
    (void)px;
    lv_display_flush_ready(display);
}

static lv_display_t *headless_display(void)
{
    static uint16_t frame[320 * 240];
    lv_display_t   *display = lv_display_create(320, 240);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, frame, NULL, sizeof(frame), LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(display, headless_flush);
    return display;
}

/* --keys "3 + 4 ENTER": press each space-separated key (see SimKeys_PressNamed). */
static void press_keys(const char *keys)
{
    char buf[512];
    snprintf(buf, sizeof(buf), "%s", keys);
    for (char *k = strtok(buf, " "); k != NULL; k = strtok(NULL, " ")) {
        if (!SimKeys_PressNamed(k)) fprintf(stderr, "unknown key: %s\n", k);
        run_for(60);
    }
}

int main(int argc, char **argv)
{
    int         zoom     = 2;
    bool        headless = false;
    const char *keys     = NULL;
    const char *shot     = NULL;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--zoom") == 0 && i + 1 < argc) zoom = atoi(argv[++i]);
        else if (strcmp(argv[i], "--keys") == 0 && i + 1 < argc) keys = argv[++i];
        else if (strcmp(argv[i], "--shot") == 0 && i + 1 < argc) shot = argv[++i];
        else if (strcmp(argv[i], "--headless") == 0) headless = true;
        else {
            fprintf(stderr, "usage: neo81-sim [--zoom 1-4] [--keys \"KEY KEY ...\"] [--shot out.bmp] [--headless]\n");
            return 2;
        }
    }
    if (zoom < 1 || zoom > 4) zoom = 2;
    setvbuf(stdout, NULL, _IOLBF, 0);

    lv_init();
    lv_tick_set_cb(tick_ms);
    lv_display_t *display;
    if (headless) {
        if (shot == NULL) {
            fprintf(stderr, "--headless needs --shot (there is no window to use)\n");
            return 2;
        }
        display         = headless_display();
        s_virtual_clock = true;
    } else {
        display = lv_sdl_window_create(320, 240);
        if (display == NULL) return 1;
        lv_sdl_window_set_zoom(display, (float)zoom);
        lv_sdl_window_set_title(display, "Neo-81");
        SDL_AddEventWatch(on_event, NULL);
        SDL_StartTextInput();
        if (shot == NULL) SimKeys_PrintHelp();
    }

#ifdef __EMSCRIPTEN__
    web_load_saves();
    (void)chdir("/save");
#endif
    App_UiInit();
    run_for(100);
    if (keys != NULL) press_keys(keys);
    if (shot != NULL) {
        run_for(200);
        bool ok = save_frame(display, shot);
        printf("%s %s\n", ok ? "saved" : "could not save", shot);
        return ok ? 0 : 1;
    }

    /* In the browser, SDL_Delay yields to the page (Emscripten ASYNCIFY). */
    for (;;) {
        SimKeys_PressQueued();
        Token_t token;
        while (PlatformSim_PopToken(&token))
            Dispatch_Token(token);
        uint32_t wait = lv_timer_handler();
        SDL_Delay(wait < 5u ? wait : 5u);
    }
}
