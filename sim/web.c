/**
 * @file    web.c
 * @brief   web.h for the browser (Emscripten).
 *
 * The desktop main loop runs unchanged: ASYNCIFY turns each SDL_Delay into
 * a return to the page. Saved data lives in /save, a folder kept in the
 * browser's IndexedDB. The page's keypad (web/shell.html) calls
 * Web_PressKey, which only queues the key's name, because the page may call
 * in while the calculator is suspended; the main loop and Platform_Delay
 * press the queued keys.
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>   /* chdir */
#include <emscripten.h>
#include "web.h"
#include "sim_keys.h"

// clang-format off: JavaScript
/* Mount /save and load what an earlier visit saved; ASYNCIFY waits for it. */
EM_ASYNC_JS(void, load_saves, (void), {
    FS.mkdir("/save");
    FS.mount(IDBFS, {}, "/save");
    await new Promise(done => FS.syncfs(true, err => {
        if (err) console.warn("could not load saved memory", err);
        done();
    }));
});
// clang-format on

void SimWeb_Start(void)
{
    load_saves();
    (void)chdir("/save");   /* platform_sim.c saves to the working directory */
}

void SimWeb_Saved(void)
{
    EM_ASM(FS.syncfs(false, function(err){}););   /* MEMFS → IndexedDB */
}

#define QUEUE_LEN 32u
static char     s_keys[QUEUE_LEN][8];
static unsigned s_head, s_count;

EMSCRIPTEN_KEEPALIVE void Web_PressKey(const char *name)
{
    if (s_count == QUEUE_LEN) return;
    snprintf(s_keys[(s_head + s_count++) % QUEUE_LEN], sizeof(s_keys[0]), "%s", name);
}

void SimWeb_PressQueued(void)
{
    while (s_count > 0) {
        char name[sizeof(s_keys[0])];
        memcpy(name, s_keys[s_head], sizeof(name));
        s_head = (s_head + 1u) % QUEUE_LEN;
        s_count--;
        (void)SimKeys_PressNamed(name);
    }
}

void SimWeb_Yield(void) { emscripten_sleep(0); }
