/**
 * @file    console_board.c
 * @brief   See console_board.h.
 *
 * Output goes only to an open terminal (DTR set); with none, it is dropped
 * rather than left to fill the CDC buffer. Key scripts run on the keypad
 * task (Keypad_RunKeys); this task keeps answering the host meanwhile.
 */

#include "console_board.h"
#include "app_init.h"
#include "board_boot.h"
#include "charger.h"
#include "console.h"
#include "keypad_scan.h"
#include "lcd.h"
#include "main.h"
#include "pi.h"
#include "storage.h"
#include "tusb.h"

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

static void keys(const char *k)
{
    Keypad_RunKeys(k);
    while (!Keypad_KeysDone())
        tud_task_ext(5, false);
}

static const console_hooks_t s_hooks = {
    .write = cdc_write, .info = info, .bq = bq, .keys = keys, .dfu = App_RequestDfu};

void ConsoleBoard_Init(void) { Console_Init(&s_hooks); }

void ConsoleBoard_Poll(void)
{
    bool open = tud_cdc_connected();
    if (open && !s_open) Console_Printf("Neo-81 console (help lists the commands)\r\n> ");
    s_open = open;

    char buf[64];
    while (tud_cdc_available()) {
        uint32_t n = tud_cdc_read(buf, sizeof buf);
        if (n == 0) break;
        Console_Input(buf, n);
    }
}
