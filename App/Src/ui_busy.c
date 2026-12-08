/**
 * @file    ui_busy.c
 * @brief   See ui_busy.h.
 *
 * The box is on LVGL's top layer, so it shows over every screen, the graph
 * included, as on the TI-81. Showing it refreshes the screen at once
 * (lv_refr_now): graphing holds LVGL while it plots, so the render loop
 * couldn't draw it, and a quick calculation still flashes it as the TI-81
 * does. The board's flush ends before it returns (lv_port_disp.c), so this
 * is safe from the calculator task (GOTCHAS #16).
 */

#include "ui_busy.h"
#include "ui_palette.h"
#include "lvgl.h"

#define BUSY_W 10
#define BUSY_H 14

static lv_obj_t *s_box;
static unsigned  s_depth;

void Busy_Init(void)
{
    s_box = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(s_box);
    lv_obj_set_size(s_box, BUSY_W, BUSY_H);
    lv_obj_align(s_box, LV_ALIGN_TOP_RIGHT, -2, 2);
    lv_obj_set_style_bg_color(s_box, lv_color_hex(COLOR_AMBER), 0);
    lv_obj_set_style_bg_opa(s_box, LV_OPA_COVER, 0);
    lv_obj_add_flag(s_box, LV_OBJ_FLAG_HIDDEN);
}

void Busy_Show(void)
{
    if (s_box == NULL || s_depth++ > 0) return;
    lv_obj_clear_flag(s_box, LV_OBJ_FLAG_HIDDEN);
    lv_refr_now(NULL);
}

void Busy_Hide(void)
{
    if (s_box == NULL || s_depth == 0 || --s_depth > 0) return;
    lv_obj_add_flag(s_box, LV_OBJ_FLAG_HIDDEN);
}
