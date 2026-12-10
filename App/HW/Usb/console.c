/**
 * @file    console.c
 * @brief   See console.h. Pure: everything outside goes through the hooks.
 */

#include "console.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "key_names.h"
#include "keypad_logic.h"

static const console_hooks_t *s_hooks;
static char                   s_line[CONSOLE_LINE_MAX];
static size_t                 s_len;
static bool                   s_after_cr; /* swallow the LF of a CR LF */
static bool                   s_watching; /* keys watch: input only stops it */

static void put(const char *s) { s_hooks->write(s, strlen(s)); }

void Console_Printf(const char *fmt, ...)
{
    char    buf[192];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    s_hooks->write(buf, (size_t)n < sizeof buf ? (size_t)n : sizeof buf - 1u);
}

const char *Console_BadKey(const char *keys)
{
    static char bad[16];
    const char *p = keys;
    for (;;) {
        p += strspn(p, " ");
        size_t n = strcspn(p, " ");
        if (n == 0) return NULL;
        char name[16];
        snprintf(name, sizeof name, "%.*s", (int)n, p);
        if (n >= sizeof name || (strcmp(name, "ON") != 0 && KeyNames_Find(name) == 0)) {
            snprintf(bad, sizeof bad, "%s", name);
            return bad;
        }
        p += n;
    }
}

static void cmd_help(void)
{
    put("help             this list\r\n"
        "info             board, power and USB state\r\n"
        "bq               the charger's registers (BQ25895, 00h-14h)\r\n"
        "keys NAME...     press keys by name: keys 2nd x^2 2 ENTER\r\n"
        "                 names: 0-9 . (-) + - * / ^ ( ) x^2 x^-1 SIN COS TAN LOG LN EE\r\n"
        "                 STO ENTER CLEAR DEL INS 2nd ALPHA X|T MATH MATRX PRGM VARS\r\n"
        "                 MODE Y= RANGE ZOOM TRACE GRAPH UP DOWN LEFT RIGHT ON\r\n"
        "keys watch       print each key pressed on the keypad, as the calculator gets\r\n"
        "                 it (the keys still work); any input stops. A repeat is offered\r\n"
        "                 for any key held; only arrows and brightness act on it\r\n"
        "lcd              the display: answering, TE, MDMA or CPU writes\r\n"
        "lcd pattern      a test pattern through the whole drawing path (corners: red\r\n"
        "                 top-left, green top-right, blue bottom-left, yellow bottom-right)\r\n"
        "lcd redraw       the calculator's screen again\r\n"
        "lcd cpu|dma      send the screen by CPU writes, or by MDMA again\r\n"
        "dfu              save, then restart into the ROM USB bootloader (as dfu-util -e)\r\n");
}

static void run(char *line)
{
    char *cmd = line + strspn(line, " ");
    if (*cmd == '\0') return;
    size_t n    = strcspn(cmd, " ");
    char  *args = cmd + n;
    if (*args != '\0') *args++ = '\0';
    args += strspn(args, " ");

    if (strcmp(cmd, "help") == 0) cmd_help();
    else if (strcmp(cmd, "info") == 0) s_hooks->info();
    else if (strcmp(cmd, "bq") == 0) s_hooks->bq();
    else if (strcmp(cmd, "dfu") == 0) {
        put("saving, then restarting into the bootloader (0483:df11)\r\n");
        s_hooks->dfu();
    } else if (strcmp(cmd, "keys") == 0 && strcmp(args, "watch") == 0) {
        put("watching the keypad (time, matrix row and column, key, TI-81 key ID);\r\n"
            "any input stops\r\n");
        s_watching = true;
        s_hooks->watch(true);
    } else if (strcmp(cmd, "keys") == 0) {
        const char *bad = Console_BadKey(args);
        if (*args == '\0') put("keys: give key names (help lists them)\r\n");
        else if (bad != NULL) Console_Printf("keys: no key named \"%s\"; nothing pressed\r\n", bad);
        else {
            s_hooks->keys(args);
            put("ok\r\n");
        }
    } else if (strcmp(cmd, "lcd") == 0) {
        static const char *const names[] = {"", "pattern", "redraw", "cpu", "dma"};
        unsigned                 i       = 0;
        while (i < sizeof names / sizeof names[0] && strcmp(args, names[i]) != 0)
            i++;
        if (i < sizeof names / sizeof names[0]) s_hooks->lcd((console_lcd_t)i);
        else Console_Printf("lcd: no \"%s\" (lcd, lcd pattern, lcd redraw, lcd cpu, lcd dma)\r\n", args);
    } else Console_Printf("%s: no such command (help lists them)\r\n", cmd);
}

void Console_KeyEvent(const kp_watch_t *k)
{
    if (!s_watching) return;
    static const char *const why[] = {
        [KP_WATCH_PRESS] = "", [KP_WATCH_REPEAT] = "  repeat", [KP_WATCH_GHOST] = "  ignored: may be a ghost", [KP_WATCH_ON_HELD] = "  ignored: held since start or off"};
    char pos[24], id[16];
    snprintf(pos, sizeof pos, "R%uC%u", (unsigned)(k->row + 1u), (unsigned)(k->col + 1u));
    uint8_t key = kp_key_id(k->row, k->col);
    if (key != 0) snprintf(id, sizeof id, "key %u", (unsigned)key);
    else snprintf(id, sizeof id, "(PA0)"); /* ON: not a TI-81 matrix key */
    Console_Printf("%8lu ms  %-6s %-6s %s%s\r\n", (unsigned long)k->ms, pos, kp_label(k->row, k->col), id,
                   k->what < sizeof why / sizeof why[0] ? why[k->what] : "  ?");
}

void Console_Init(const console_hooks_t *hooks)
{
    s_hooks    = hooks;
    s_len      = 0;
    s_after_cr = false;
    s_watching = false;
}

void Console_Input(const char *buf, size_t n)
{
    if (s_watching && n > 0) { /* the whole read: a typed line isn't run */
        bool lf_of_crlf = s_after_cr && n == 1 && buf[0] == '\n';
        s_after_cr      = false;
        if (lf_of_crlf) return;
        s_watching = false;
        s_hooks->watch(false);
        put("stopped\r\n> ");
        return;
    }
    for (size_t i = 0; i < n; i++) {
        char c = buf[i];
        if (c == '\n' && s_after_cr) {
            s_after_cr = false;
            continue;
        }
        s_after_cr = (c == '\r');
        if (c == '\r' || c == '\n') {
            put("\r\n");
            s_line[s_len] = '\0';
            run(s_line);
            s_len = 0;
            if (s_watching) return; /* the rest of this read would stop it */
            put("> ");
        } else if (c == '\b' || c == 0x7F) {
            if (s_len > 0) {
                s_len--;
                put("\b \b");
            }
        } else if (c >= ' ' && c < 0x7F && s_len < CONSOLE_LINE_MAX - 1u) {
            s_line[s_len++] = c;
            s_hooks->write(&c, 1);
        }
    }
}
