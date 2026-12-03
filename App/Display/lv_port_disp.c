/**
 * @file    lv_port_disp.c
 * @brief   LVGL display port for the main board's panel.
 *
 * Logical canvas 320 × 240 landscape, RGB565, rendered in partial strips of
 * 10 rows in internal RAM and written to the panel by Lcd_Flush(), which
 * rotates each strip into the panel's native order (App/HW/Display).
 */

#include "lv_port_disp.h"
#include "lcd.h"

#define LOG_W          320
#define LOG_H          240
#define BYTE_PER_PIXEL (LV_COLOR_FORMAT_GET_SIZE(LV_COLOR_FORMAT_RGB565))

static void disp_flush(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    Lcd_Flush(area->x1, area->y1, area->x2, area->y2, (const uint16_t *)(const void *)px_map);
    lv_display_flush_ready(disp);
}

void lv_port_disp_init(void)
{
    lv_display_t *disp = lv_display_create(LOG_W, LOG_H);
    lv_display_set_flush_cb(disp, disp_flush);

    /* 4-byte aligned, so the cast to uint16_t pixels is safe. */
    static uint8_t buf[LOG_W * 10 * BYTE_PER_PIXEL] __attribute__((aligned(4)));
    lv_display_set_buffers(disp, buf, NULL, sizeof(buf), LV_DISPLAY_RENDER_MODE_PARTIAL);
}
