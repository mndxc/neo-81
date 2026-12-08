/**
 * @file    lv_port_disp.c
 * @brief   LVGL display port for the main board's panel.
 *
 * LVGL draws the logical 320 × 240 landscape screen, RGB565, straight into
 * the driver's whole frame (direct mode: only what changed is redrawn).
 * Once a refresh's last area is drawn, the rectangle around all of them
 * goes to the panel from TE in its native row order (Lcd_FlushFrame), so
 * no refresh tears (TECHNICAL "Display"). The flush ends before it returns,
 * so a refresh may run from any task that holds the LVGL lock (GOTCHAS #16).
 */

#include "lv_port_disp.h"
#include "lcd.h"

#define LOG_W 320
#define LOG_H 240

/* The rectangle around this refresh's areas so far. */
static lv_area_t s_dirty;
static bool      s_any;

static void disp_flush(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    (void)px_map; /* the frame itself */
    if (!s_any) {
        s_dirty = *area;
        s_any   = true;
    } else {
        if (area->x1 < s_dirty.x1) s_dirty.x1 = area->x1;
        if (area->y1 < s_dirty.y1) s_dirty.y1 = area->y1;
        if (area->x2 > s_dirty.x2) s_dirty.x2 = area->x2;
        if (area->y2 > s_dirty.y2) s_dirty.y2 = area->y2;
    }
    if (lv_display_flush_is_last(disp)) {
        Lcd_FlushFrame(s_dirty.x1, s_dirty.y1, s_dirty.x2, s_dirty.y2);
        s_any = false;
    }
    lv_display_flush_ready(disp);
}

void lv_port_disp_init(void)
{
    lv_display_t *disp = lv_display_create(LOG_W, LOG_H);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(disp, disp_flush);
    lv_display_set_buffers(disp, Lcd_Frame(), NULL, LCD_FRAME_PX * sizeof(uint16_t),
                           LV_DISPLAY_RENDER_MODE_DIRECT);
}
