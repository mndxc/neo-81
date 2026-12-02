/* console.c — USB CDC console with a USART1 mirror.
 *
 * Everything printed goes to both the USB serial port (when a terminal has it
 * open) and USART1 at 115200 8N1 on J6 pin 6 (PA9 TX) / pin 7 (PA10 RX), the
 * debug header [PIN_PLAN "Power, USB, debug, clocks"; FIRST_FLASH "SWD
 * fallback"]. Commands are accepted from either. Output written before the
 * first USB terminal opens the port is kept (up to BOOTLOG_SIZE) and
 * replayed when it does, so the boot report is never lost.
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "console.h"
#include "board.h"
#include "gpio.h"
#include "tick.h"
#include "tusb.h"

#define BOOTLOG_SIZE 3072
static char s_bootlog[BOOTLOG_SIZE];
static size_t s_bootlog_len;
static bool s_bootlog_open = true;    /* capture until the first USB connect */
static bool s_was_connected;
static bool s_in_poll;

void con_init(void)
{
    /* USART1: kernel clock rcc_pclk2 = 100 MHz (USART16SEL reset value),
     * BRR = 100 MHz / 115200 = 868. AF7 on PA9/PA10 (DS12110 Table 10). */
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
    (void)RCC->APB2ENR;
    gpio_af(PIN_DBG_TX, 7, GPIO_PP, GPIO_NOPULL, GPIO_SPEED_LOW);
    gpio_af(PIN_DBG_RX, 7, GPIO_PP, GPIO_PULLUP, GPIO_SPEED_LOW);
    USART1->CR1 = 0;
    USART1->BRR = 100000000u / 115200u;
    USART1->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_UE;
}

static void uart_write(const char *s, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        /* ≈ 87 µs per byte; the timeout only guards against a dead UART */
        if (!wait_bits(&USART1->ISR, USART_ISR_TXE_TXFNF, USART_ISR_TXE_TXFNF, 2000)) return;
        USART1->TDR = (uint8_t)s[i];
    }
}

static void cdc_write(const char *s, size_t n)
{
    if (!tud_cdc_connected()) return;
    uint32_t start = millis();
    while (n) {
        uint32_t k = tud_cdc_write(s, (uint32_t)n);
        s += k; n -= k;
        if (n) {
            tud_cdc_write_flush();
            tud_task();
            /* Terminal not reading: drop rather than hang the firmware. */
            if ((uint32_t)(millis() - start) > 300) return;
        }
    }
    tud_cdc_write_flush();
}

static void raw_write(const char *s, size_t n)
{
    if (s_bootlog_open) {
        size_t room = BOOTLOG_SIZE - s_bootlog_len;
        size_t k = n < room ? n : room;
        memcpy(s_bootlog + s_bootlog_len, s, k);
        s_bootlog_len += k;
    }
    uart_write(s, n);
    cdc_write(s, n);
}

void con_write(const char *s, size_t n)
{
    /* LF → CR LF for terminals */
    size_t start = 0;
    for (size_t i = 0; i < n; i++) {
        if (s[i] == '\n') {
            raw_write(s + start, i - start);
            raw_write("\r\n", 2);
            start = i + 1;
        }
    }
    if (start < n) raw_write(s + start, n - start);
}

void con_puts(const char *s) { con_write(s, strlen(s)); }

void con_printf(const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if ((size_t)n >= sizeof buf) n = sizeof buf - 1;
    con_write(buf, (size_t)n);
}

void con_usb_start(void)
{
    /* OTG_FS core clock and pins: PA11 D−, PA12 D+ as AF10, no pulls; the
     * internal PHY needs no external pull-up or series resistor
     * [IC_GUIDE §10 Parts "D+/D− straight to PA12/PA11"]. */
    gpio_af(PIN_USB_DM, 10, GPIO_PP, GPIO_NOPULL, GPIO_SPEED_HIGH);
    gpio_af(PIN_USB_DP, 10, GPIO_PP, GPIO_NOPULL, GPIO_SPEED_HIGH);
    RCC->AHB1ENR |= RCC_AHB1ENR_USB2OTGFSEN;
    (void)RCC->AHB1ENR;
    /* No ULPI clock in sleep for the FS core (only the internal PHY is used). */
    RCC->AHB1LPENR &= ~RCC_AHB1LPENR_USB2OTGFSULPILPEN;

    const tusb_rhport_init_t init = { .role = TUSB_ROLE_DEVICE, .speed = TUSB_SPEED_FULL };
    tusb_rhport_init(BOARD_TUD_RHPORT, &init);
}

void OTG_FS_IRQHandler(void) { tusb_int_handler(0, true); }

bool con_usb_connected(void) { return tud_cdc_connected(); }
bool con_usb_mounted(void) { return tud_mounted(); }

void con_poll(void)
{
    if (s_in_poll) return;
    s_in_poll = true;
    tud_task();
    bool now = tud_cdc_connected();
    if (now && !s_was_connected) {
        /* First terminal: replay what was printed before it opened the port. */
        if (s_bootlog_open) {
            s_bootlog_open = false;
            cdc_write("\r\n--- boot log ---\r\n", 20);
            cdc_write(s_bootlog, s_bootlog_len);
            cdc_write("--- end of boot log ---\r\n> ", 27);
        } else {
            cdc_write("\r\n> ", 4);
        }
    }
    s_was_connected = now;
    s_in_poll = false;
}

int con_getc(void)
{
    if (USART1->ISR & USART_ISR_ORE) USART1->ICR = USART_ICR_ORECF;
    if (USART1->ISR & USART_ISR_RXNE_RXFNE) return (int)(USART1->RDR & 0xFFu);
    if (tud_cdc_connected() && tud_cdc_available()) return tud_cdc_read_char();
    return -1;
}
