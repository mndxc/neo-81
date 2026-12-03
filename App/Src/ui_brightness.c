/**
 * @file    ui_brightness.c
 * @brief   See ui_brightness.h.
 *
 * The indicator is one label on LVGL's top layer, so it shows over every
 * screen, as the TI-81's contrast digit does (guidebook p. 1-5). It stays
 * until the next key that isn't a brightness step.
 */

#include "ui_brightness.h"
#include "platform.h"
#include "ui_palette.h"
#include "ui_shared.h"
#include "lvgl.h"

static uint8_t   s_level = BRIGHTNESS_DEFAULT;
static lv_obj_t *s_indicator;

void Brightness_Init(void)
{
    s_indicator = lv_label_create(lv_layer_top());
    lv_obj_set_style_text_font(s_indicator, &jetbrains_mono_24, 0);
    lv_obj_set_style_text_color(s_indicator, lv_color_hex(COLOR_WHITE), 0);
    lv_obj_set_style_bg_color(s_indicator, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_indicator, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_hor(s_indicator, 4, 0);
    lv_obj_align(s_indicator, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_label_set_text(s_indicator, "0");
    lv_obj_add_flag(s_indicator, LV_OBJ_FLAG_HIDDEN);
}

uint8_t Brightness_Get(void)
{
    return s_level;
}

void Brightness_Set(uint8_t level)
{
    s_level = level < BRIGHTNESS_LEVELS ? level : (uint8_t)(BRIGHTNESS_LEVELS - 1u);
    Platform_SetBrightness(s_level);
}

bool Brightness_HandleKey(Token_t t)
{
    bool step = t == TOKEN_BRIGHT_UP || t == TOKEN_BRIGHT_DOWN;
    if (!step) {
        if (s_indicator != NULL && !lv_obj_has_flag(s_indicator, LV_OBJ_FLAG_HIDDEN)) {
            Platform_LvglLock();
            lv_obj_add_flag(s_indicator, LV_OBJ_FLAG_HIDDEN);
            Platform_LvglUnlock();
        }
        return false;
    }

    if (t == TOKEN_BRIGHT_UP && s_level + 1u < BRIGHTNESS_LEVELS) Brightness_Set((uint8_t)(s_level + 1u));
    if (t == TOKEN_BRIGHT_DOWN && s_level > 0u) Brightness_Set((uint8_t)(s_level - 1u));

    if (s_indicator != NULL) {
        char digit[2] = {(char)('0' + s_level), '\0'};
        Platform_LvglLock();
        lv_label_set_text(s_indicator, digit);
        lv_obj_clear_flag(s_indicator, LV_OBJ_FLAG_HIDDEN);
        Platform_LvglUnlock();
    }
    return true;
}
