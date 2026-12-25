/**
 * @file    console_board.c
 * @brief   See console_board.h.
 *
 * Output goes only to an open terminal (DTR set); with none, it is dropped
 * rather than left to fill the CDC buffer. Key scripts run on the keypad
 * task (Keypad_RunKeys); this task keeps answering the host meanwhile.
 * keys watch: the keypad task notes each key it hands on (Keypad_Watch),
 * and each poll here prints what has come since.
 */

#include "console_board.h"
#include "app_init.h"
#include "board_boot.h"
#include "charger.h"
#include "console.h"
#include "keypad_scan.h"
#include "lcd.h"
#include "lcd_logic.h"
#include "main.h"
#include "pi.h"
#include "platform.h"
#include "storage.h"
#include "thermal.h"
#include "tusb.h"
#include "ui_main_display.h"

/* The ROM bootloader's version byte [AN2606 Table 3, H74x/75x row]. */
#define BOOTLOADER_VERSION_ADDR 0x1FF1E7FEu

static bool s_open; /* a terminal has the port */

static void cdc_write(const char *s, size_t n)
{
    while (n > 0 && tud_cdc_connected()) {
        uint32_t k = tud_cdc_write(s, (uint32_t)n);
        s += k;
        n -= k;
        if (n > 0) {
            tud_cdc_write_flush();
            tud_task_ext(1, false); /* let the IN transfer drain */
        }
    }
    tud_cdc_write_flush();
}

static const char *rev_name(uint16_t rev)
{
    return rev == 0x1003u ? "Y" : rev == 0x2003u ? "V"
                                                 : "?";
}

static const char *adv_name(cc_adv_t a)
{
    static const char *const n[] = {"none", "Default", "1.5 A", "3.0 A"};
    return (unsigned)a < 4u ? n[a] : "?";
}

static const char *bus_name(usb_bus_t b)
{
    static const char *const n[] = {"not configured", "configured", "suspended"};
    return (unsigned)b < 3u ? n[b] : "?";
}

static void info(void)
{
    Console_Printf("board    REV_ID 0x%04X (%s), ROM bootloader 0x%02X, CPU %lu MHz\r\n", Board_RevId(),
                   rev_name(Board_RevId()), *(const volatile uint8_t *)BOOTLOADER_VERSION_ADDR,
                   (unsigned long)(SystemCoreClock / 1000000u));
    Console_Printf("panel    %s%s%s; flash %s\r\n", Lcd_IsPresent() ? "answering" : "not answering",
                   !Lcd_IsPresent() ? "" : Lcd_TeOk() ? ", TE seen"
                                                      : ", no TE",
                   !Lcd_IsPresent() ? "" : Lcd_DmaOk() ? ", MDMA"
                                                       : ", CPU writes",
                   Storage_IsPresent() ? "answering" : "not answering");

    charger_status_t c;
    Charger_GetStatus(&c);
    if (!c.present) {
        Console_Printf("charger  not answering\r\n");
    } else {
        Console_Printf("charger  VBUS %s, CC %s, input %s%lu mA, cell %s\r\n", c.vbus_good ? "good" : "absent",
                       adv_name(c.adv), c.input.hiz ? "off (HIZ), else " : "", (unsigned long)c.input.iinlim_ma,
                       c.cell_seen ? "seen" : "not seen yet");
        if (c.batv_known)
            Console_Printf("battery  %lu.%02lu V\r\n", (unsigned long)(c.batv_mv / 1000u),
                           (unsigned long)(c.batv_mv % 1000u / 10u));
        else Console_Printf("battery  no reading yet\r\n");
    }
    Console_Printf("usb      %s\r\n", bus_name(c.bus));
    Console_Printf("pi       %s\r\n", Pi_IsOn() ? "on" : "off");
    int32_t  die;
    uint32_t vdda;
    if (Thermal_Last(&die, &vdda))
        Console_Printf("temp     MCU die %s%ld.%ld C (VDDA %lu mV); charging %s\r\n", die < 0 ? "-" : "",
                       (long)((die < 0 ? -die : die) / 10), (long)((die < 0 ? -die : die) % 10), (unsigned long)vdda,
                       Thermal_ChargeAllowed() ? "allowed" : "BLOCKED by temperature");
    else Console_Printf("temp     no reading\r\n");
}

static void bq(void)
{
    uint8_t lo[0x0C], hi[0x14 - 0x0C];
    if (!Charger_ReadRegs(0x00, lo, sizeof lo) || !Charger_ReadRegs(0x0D, hi, sizeof hi)) {
        Console_Printf("bq: the charger isn't answering\r\n");
        return;
    }
    for (uint8_t r = 0; r <= 0x14; r++) {
        if (r == 0x0C) Console_Printf("  0Ch  --  (read only by the 1 s poll: reading clears its faults)\r\n");
        else Console_Printf("  %02Xh  %02X\r\n", r, r < 0x0C ? lo[r] : hi[r - 0x0D]);
    }
}

/* The test pattern exactly as LVGL sends a full refresh: drawn into the
 * frame and sent from TE in native-row chunks (Lcd_FlushFrame), under the
 * LVGL lock so no refresh interleaves. The calculator's own drawing (its
 * cursor blinks) is paused until redraw(), so the pattern stays up. */
static void draw_pattern(void)
{
    Platform_LvglLock();
    UiDisplay_PauseDrawing(true);
    uint16_t *frame = Lcd_Frame();
    for (unsigned y = 0; y < LCD_LOGICAL_H; y++)
        for (unsigned x = 0; x < LCD_LOGICAL_W; x++)
            frame[y * LCD_LOGICAL_W + x] = lcd_pattern_px(x, y);
    Lcd_FlushFrame(0, 0, (int)LCD_LOGICAL_W - 1, (int)LCD_LOGICAL_H - 1);
    Platform_LvglUnlock();
}

static void redraw(void)
{
    Platform_LvglLock();
    UiDisplay_PauseDrawing(false);
    Platform_LvglUnlock();
}

static void lcd(console_lcd_t what)
{
    if (!Lcd_IsPresent()) {
        Console_Printf("lcd: the panel didn't answer at start-up (no ID): check the FFC, then bring-up's lcd id\r\n");
        return;
    }
    switch (what) {
    case CONSOLE_LCD_PATTERN:
        draw_pattern();
        Console_Printf("pattern drawn by %s. Red top-left, green top-right, blue bottom-left, yellow\r\n"
                       "bottom-right; a white frame; a white staircase on grey bands. It stays until\r\n"
                       "lcd redraw (or lcd cpu, lcd dma); the keys still work, unseen\r\n",
                       Lcd_DmaOk() ? "MDMA" : "CPU writes");
        return;
    case CONSOLE_LCD_REDRAW: redraw(); break;
    case CONSOLE_LCD_CPU:
    case CONSOLE_LCD_DMA:
        Platform_LvglLock();
        bool dma = Lcd_UseDma(what == CONSOLE_LCD_DMA);
        Platform_LvglUnlock();
        if (what == CONSOLE_LCD_DMA && !dma) Console_Printf("the MDMA failed earlier: CPU writes until a restart\r\n");
        redraw(); /* the whole screen through the new path at once */
        break;
    case CONSOLE_LCD_STATUS: break;
    }
    Console_Printf("panel answering, %s, %s\r\n", Lcd_TeOk() ? "TE seen" : "no TE",
                   Lcd_DmaOk() ? "MDMA" : "CPU writes");
}

static void keys(const char *k)
{
    Keypad_RunKeys(k);
    while (!Keypad_KeysDone())
        tud_task_ext(5, false);
}

static const console_hooks_t s_hooks = {
    .write = cdc_write, .info = info, .bq = bq, .keys = keys, .watch = Keypad_Watch, .lcd = lcd, .dfu = App_RequestDfu};

void ConsoleBoard_Init(void) { Console_Init(&s_hooks); }

void ConsoleBoard_Poll(void)
{
    bool open = tud_cdc_connected();
    if (open && !s_open) Console_Printf("Neo-81 console (help lists the commands)\r\n> ");
    if (!open && s_open) { /* the terminal went: a watch stops with it */
        Keypad_Watch(false);
        Console_Init(&s_hooks);
    }
    s_open = open;

    kp_watch_t w;
    while (Keypad_NextWatched(&w))
        Console_KeyEvent(&w);

    char buf[64];
    while (tud_cdc_available()) {
        uint32_t n = tud_cdc_read(buf, sizeof buf);
        if (n == 0) break;
        Console_Input(buf, n);
    }
}
