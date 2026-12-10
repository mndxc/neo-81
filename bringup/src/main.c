/*
 * main.c — Neo-81 main board bring-up firmware (rev 1, STM32H743VGT6).
 *
 * One image, one text menu over the USB serial port (and USART1 on J6):
 *   program 1  USB CDC serial, clocks, REV_ID, bootloader byte   -> "info"
 *   program 2  BQ25895 register dump, charging on/off            -> "bq ..."
 *   program 3  backlight on PD12                                 -> "bl ..."
 *   program 4  display init and test pattern over the FMC        -> "lcd ..."
 *   program 5  keypad scan                                       -> "key"
 *   program 6  W25Q128 read/write over QUADSPI                   -> "qspi ..."
 * At boot only program 1 and the charger's start-up rules run; everything
 * else waits for its command. See bringup/README.md.
 */
#include <stdlib.h>
#include <string.h>
#include "board.h"
#include "gpio.h"
#include "tick.h"
#include "clock.h"
#include "rev_policy.h"
#include "console.h"
#include "bq25895.h"
#include "backlight.h"
#include "backlight_seq.h"
#include "lcd.h"
#include "keypad.h"
#include "qspi.h"
#include "tusb.h"

void system_request_dfu(void);

#define BL_DEFAULT_EDGES 8       /* mid brightness (45 mA typ) for "lcd" */

static void print_info(void)
{
    const clock_status_t *c = &g_clock;
    con_puts("\nNeo-81 main board bring-up, built " __DATE__ " " __TIME__ "\n");
    const volatile uint32_t *uid = (const volatile uint32_t *)UID_BASE;
    con_printf("  MCU        : DEV_ID 0x%03X, REV_ID 0x%04X (rev %s), UID %08lX%08lX%08lX\n", c->dev_id,
               c->rev_id, c->rev_name, (unsigned long)uid[0], (unsigned long)uid[1], (unsigned long)uid[2]);
    con_printf("  bootloader : 0x%02X at 0x1FF1E7FE (%s)\n", c->bootloader_version,
               bootloader_note(c->bootloader_version));
    con_printf("  supply     : LDO, ACTVOSRDY %u, VOS1 ready %u, PWR_CR3 0x%08lX -> 0x%08lX\n", c->actvos_ok,
               c->vos_ok, (unsigned long)c->pwr_cr3_before, (unsigned long)c->pwr_cr3_after);
    con_printf("  clocks     : SYSCLK %lu MHz from %s; HCLK 200, APB 100, FMC 80 (PLL1Q), QSPI 50 MHz%s\n",
               (unsigned long)(c->sysclk_hz / 1000000u),
               c->sysclk_on_pll ? (c->hse_ok ? "PLL1 <- HSE 8 MHz" : "PLL1 <- HSI 64 MHz (HSE DID NOT START)")
                                : "HSI 64 MHz (PLL FAILED)",
               c->sysclk_on_pll ? "" : " [not true: PLL off]");
    con_printf("  LSE        : LSEDRV %u written (read back %u), %s\n", c->lsedrv, c->lsedrv_written,
               c->lse_ok ? "running" : (c->lse_wait_timed_out ? "NOT READY (timed out)" : "not ready yet"));
    if (c->lse_ok) con_printf("               ready %lu ms after boot\n", (unsigned long)c->lse_ready_ms);
    con_printf("  USB        : USB33DEN set, USB33RDY %u; HSI48 %u; CRS %s, TRIM %lu, ISR 0x%08lX\n", c->usb33rdy,
               c->hsi48_ok, !c->crs_running                      ? "not running"
               : (clock_crs_isr() & CRS_ISR_SYNCOKF) ? (c->crs_on_lse ? "synced to LSE" : "synced to USB SOF")
                                                     : (c->crs_on_lse ? "on LSE, NO SYNC yet" : "on USB SOF, NO SYNC yet"),
               (unsigned long)clock_crs_trim(), (unsigned long)clock_crs_isr());
    con_printf("               mounted %u, terminal open %u\n", con_usb_mounted(), con_usb_connected());
    if (!c->usb33rdy)
        con_puts("               USB33RDY = 0: if this boot came from DFU \":leave\" on a bootloader < V9.1,\n"
                 "               PWR_CR3 is locked until a power cycle [IC_GUIDE §1 Gotchas]\n");
    con_printf("  pins       : PA0 (ON) %s, PB0 (PI_EN) reads %u (input, never driven), PB7 (OTG) low\n",
               gpio_read(PIN_KEY_POWER) ? "high (released)" : "LOW (pressed?)", gpio_read(PIN_PI_EN));
    con_printf("  backlight  : %s\n", backlight_level() ? "on" : "off");
    bq_print_brief();
    con_printf("  uptime     : %lu ms\n", (unsigned long)millis());
}

static void print_help(void)
{
    con_puts("Commands:\n"
             "  info                 board, clocks, USB, bootloader, charger summary   (program 1)\n"
             "  bq                   charger registers now (decoded)                   (program 2)\n"
             "  bq boot              charger registers as found at boot\n"
             "  bq init              re-apply start-up rules (ICHG 512 mA, watchdog off, detection off)\n"
             "  bq chg off | on      charging off (for a bench supply on J3) / back on\n"
             "  bq adc               one-shot ADC: VBAT, VSYS, VBUS, ICHG, TS\n"
             "  bl <4..16> | bl off  backlight: 4 = brightest allowed, 16 = dimmest   (program 3)\n"
             "  lcd                  reset, ID, init, colour bars, backlight on        (program 4)\n"
             "  lcd id | bus | te    ID read only / data-line test / count TE pulses\n"
             "  lcd fill r|g|b|w|k   fill the screen; lcd off; lcd timing\n"
             "  key                  keypad scan, any key on the console stops         (program 5)\n"
             "  qspi                 flash ID and status                               (program 6)\n"
             "  qspi test            erase + program + verify the last 4 KB sector\n"
             "  dfu                  reboot into the ROM USB DFU bootloader\n"
             "  reset                software reset\n");
}

static void cmd_bq(int argc, char **argv)
{
    if (argc == 1) { bq_print_dump(); return; }
    if (!strcmp(argv[1], "boot")) { bq_print_boot_snapshot(); return; }
    if (!strcmp(argv[1], "init")) { con_puts(bq_apply_rules() ? "rules applied\n" : "FAILED\n"); return; }
    if (!strcmp(argv[1], "adc"))  { if (!bq_adc_oneshot()) con_puts("ADC read failed\n"); return; }
    if (!strcmp(argv[1], "chg") && argc == 3) {
        bool on = !strcmp(argv[2], "on");
        if (!on && strcmp(argv[2], "off")) { con_puts("bq chg on|off\n"); return; }
        bool ok = bq_set_charging(on);
        con_printf("charging %s: %s (REG03 CHG_CONFIG read back)\n", on ? "on" : "off", ok ? "done" : "FAILED");
        return;
    }
    con_puts("bq | bq boot | bq init | bq chg on|off | bq adc\n");
}

static void cmd_bl(int argc, char **argv)
{
    if (argc != 2) { con_puts("bl <4..16> | bl off\n"); return; }
    if (!strcmp(argv[1], "off")) { backlight_off(); con_puts("backlight off (PD12 low)\n"); return; }
    int n = atoi(argv[1]);
    if (!bl_edges_valid(n)) {
        con_printf("refused: %d edges. Never fewer than %d (1-3 can exceed the panel's 80 mA) and at most %d\n"
                   "  [IC_GUIDE §6 Firmware rule 2]\n", n, BL_EDGES_MIN, BL_EDGES_MAX);
        return;
    }
    backlight_set(n);
    uint32_t t = bl_total_ma_x100(n, false), w = bl_total_ma_x100(n, true);
    con_printf("backlight %d edges: about %lu.%02lu mA typ, %lu.%02lu mA worst case (IC_GUIDE §6 table)\n", n,
               (unsigned long)(t / 100u), (unsigned long)(t % 100u), (unsigned long)(w / 100u),
               (unsigned long)(w % 100u));
}

static void cmd_lcd(int argc, char **argv)
{
    if (argc == 1) { lcd_init_and_test(BL_DEFAULT_EDGES); return; }
    if (!strcmp(argv[1], "id")) {
        uint16_t id[4];
        lcd_hw_reset();
        bool ok = lcd_read_id(id);
        con_printf("panel ID (D3h): %04X %04X %04X %04X -> %s\n", id[0], id[1], id[2], id[3],
                   ok ? "ILI9341 OK" : "MISMATCH");
        return;
    }
    if (!strcmp(argv[1], "bus")) { lcd_bus_test(); return; }
    if (!strcmp(argv[1], "off")) { lcd_off(); con_puts("backlight off, display off, sleep in\n"); return; }
    if (!strcmp(argv[1], "timing")) { lcd_print_timing(); return; }
    if (!strcmp(argv[1], "te")) {
        uint32_t n;
        lcd_te_seen(1000, &n);
        con_printf("TE: %lu rising edges in 1 s (expect about 70 after \"lcd\")\n", (unsigned long)n);
        return;
    }
    if (!strcmp(argv[1], "fill") && argc == 3) {
        static const struct { char k; uint16_t c; } cols[] = {
            { 'r', 0xF800 }, { 'g', 0x07E0 }, { 'b', 0x001F }, { 'w', 0xFFFF }, { 'k', 0x0000 } };
        for (unsigned i = 0; i < sizeof cols / sizeof cols[0]; i++)
            if (argv[2][0] == cols[i].k) { lcd_fill(cols[i].c); return; }
    }
    con_puts("lcd | lcd id | lcd bus | lcd te | lcd fill r|g|b|w|k | lcd off | lcd timing\n");
}

static void cmd_qspi(int argc, char **argv)
{
    if (argc == 1) {
        qspi_info_t info;
        qspi_boot(&info);
        qspi_print_info(&info);
        return;
    }
    if (!strcmp(argv[1], "test")) { qspi_test(); return; }
    con_puts("qspi | qspi test\n");
}

static void dispatch(char *line)
{
    char *argv[6];
    int argc = 0;
    for (char *t = strtok(line, " \t"); t && argc < 6; t = strtok(NULL, " \t")) argv[argc++] = t;
    if (!argc) return;
    if (!strcmp(argv[0], "help") || !strcmp(argv[0], "?")) print_help();
    else if (!strcmp(argv[0], "info")) print_info();
    else if (!strcmp(argv[0], "bq")) cmd_bq(argc, argv);
    else if (!strcmp(argv[0], "bl")) cmd_bl(argc, argv);
    else if (!strcmp(argv[0], "lcd")) cmd_lcd(argc, argv);
    else if (!strcmp(argv[0], "key")) keypad_run();
    else if (!strcmp(argv[0], "qspi")) cmd_qspi(argc, argv);
    else if (!strcmp(argv[0], "dfu")) {
        /* Before a DFU jump: backlight off; the Pi is never on in bring-up
         * [IC_GUIDE §4 Firmware rule 6, §6 Firmware rule 5]. */
        con_puts("rebooting into ROM DFU (0483:df11)...\n");
        backlight_off();
        delay_ms(50);
        system_request_dfu();
    }
    else if (!strcmp(argv[0], "reset")) { con_puts("reset\n"); delay_ms(50); NVIC_SystemReset(); }
    else con_printf("unknown command \"%s\" (try help)\n", argv[0]);
}

static void idle(void)
{
    con_poll();
    clock_poll();
}

int main(void)
{
    clock_init();
    mpu_init();
    board_pins_init();
    con_init();
    g_idle_hook = idle;

    con_puts("\n\nNeo-81 bring-up: boot\n");
    bq_boot();                           /* first thing on I²C1 [IC_GUIDE §2 Firmware] */
    clock_wait_lse_for_usb(5000);        /* rev Y only: CRS needs the LSE first */
    clock_poll();
    con_usb_start();
    print_info();
    con_puts("Type help for commands.\n> ");

    char line[96];
    size_t len = 0;
    int prev = 0;
    for (;;) {
        idle();
        int ch = con_getc();
        if (ch < 0) continue;
        if (ch == '\n' && prev == '\r') { prev = ch; continue; }   /* CR LF = one line */
        prev = ch;
        if (ch == '\r' || ch == '\n') {
            con_puts("\n");
            line[len] = 0;
            dispatch(line);
            len = 0;
            con_puts("> ");
        } else if ((ch == 0x08 || ch == 0x7F) && len) {
            len--;
            con_puts("\b \b");
        } else if (ch >= 0x20 && ch < 0x7F && len < sizeof line - 1) {
            line[len++] = (char)ch;
            char e = (char)ch;
            con_write(&e, 1);
        }
    }
}
