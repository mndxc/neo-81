/* console.h — text console on USB CDC, mirrored to USART1 (J6 pins 6/7). */
#ifndef CONSOLE_H
#define CONSOLE_H

#include <stddef.h>
#include <stdbool.h>

void con_init(void);                       /* USART1 + boot-log capture */
void con_usb_start(void);                  /* TinyUSB device stack */
void con_poll(void);                       /* service USB; replay boot log on connect */
void con_write(const char *s, size_t n);
void con_puts(const char *s);
void con_printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
int  con_getc(void);                       /* -1 if nothing waiting */
bool con_usb_connected(void);
bool con_usb_mounted(void);

#endif
