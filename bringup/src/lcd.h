/* lcd.h — program 4: display init and test pattern over the FMC. */
#ifndef LCD_H
#define LCD_H

#include <stdint.h>
#include <stdbool.h>

void lcd_hw_reset(void);
bool lcd_read_id(uint16_t out[4]);
bool lcd_init_and_test(int backlight_edges);   /* 0 = leave the backlight off */
bool lcd_fill(uint16_t rgb565);
bool lcd_bus_test(void);
void lcd_off(void);
void lcd_print_timing(void);
bool lcd_te_seen(uint32_t window_ms, uint32_t *edges);

#endif
