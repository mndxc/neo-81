/**
 * @file    ui_battery.c
 * @brief   See ui_battery.h.
 *
 * On LVGL's top layer, left of the busy box (ui_busy.c), so both show at
 * once. While the brightness digit is up it covers part of the battery,
 * until the next key.
 */

#include "ui_battery.h"
#include "platform.h"
#include "ui_palette.h"
#include "lvgl.h"

#define BATTERY_W 18
#define BATTERY_H 10
#define TIP_W     2
#define TIP_H     4
#define CHARGE_W  3 /* what is left: a sliver at the closed end */
#define CHECK_MS  1000u

static lv_obj_t *s_battery;

static lv_obj_t *bar(int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *o = lv_obj_create(s_battery);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, w, h);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_style_bg_color(o, lv_color_hex(COLOR_AMBER), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    return o;
}

/* In lv_timer_handler(): the LVGL lock is already held (GOTCHAS #4). */
static void check(lv_timer_t *timer)
{
    (void)timer;
    bool shown = !lv_obj_has_flag(s_battery, LV_OBJ_FLAG_HIDDEN);
    bool low   = Platform_BatteryLow();
    if (low == shown) return;
    if (low) lv_obj_clear_flag(s_battery, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(s_battery, LV_OBJ_FLAG_HIDDEN);
}

void Battery_Init(void)
{
    s_battery = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(s_battery);
    lv_obj_set_size(s_battery, BATTERY_W + TIP_W, BATTERY_H);
    lv_obj_align(s_battery, LV_ALIGN_TOP_RIGHT, -16, 4);
    lv_obj_set_style_bg_color(s_battery, lv_color_hex(COLOR_BLACK), 0);
    lv_obj_set_style_bg_opa(s_battery, LV_OPA_COVER, 0);

    lv_obj_t *body = bar(0, 0, BATTERY_W, BATTERY_H);
    lv_obj_set_style_bg_opa(body, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(body, lv_color_hex(COLOR_AMBER), 0);
    lv_obj_set_style_border_width(body, 1, 0);
    (void)bar(BATTERY_W, (BATTERY_H - TIP_H) / 2, TIP_W, TIP_H);
    (void)bar(2, 2, CHARGE_W, BATTERY_H - 4);

    lv_obj_add_flag(s_battery, LV_OBJ_FLAG_HIDDEN);
    (void)lv_timer_create(check, CHECK_MS, NULL);
}
