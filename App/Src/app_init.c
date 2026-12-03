/**
 * @file    app_init.c
 * @brief   Application start-up on the board — RTOS objects, tasks, the
 *          LVGL render loop. See app_init.h.
 *
 * Tasks (CMSIS-RTOS v2 over FreeRTOS; every stack comes from the FreeRTOS
 * heap in DTCM):
 *   defaultTask  (CubeMX, 4096 words)  LVGL init, then lv_timer_handler()
 *   calcCore     (2048 words)          Dispatch_Token() for each queued token
 *   keypad       (1024 words)          the 5 ms key scan (keypad_scan.c); above
 *                                      normal, so ON still breaks a busy program
 *
 * Start-up order for the screen: panel init and a black frame (Lcd_Init),
 * the calculator builds its screens and restores the saved brightness, the
 * first real frame is drawn, then the backlight comes on.
 */

#include "app_init.h"
#include "app_common.h"
#include "backlight.h"
#include "board_boot.h"
#include "charger.h"
#include "keypad_scan.h"
#include "lcd.h"
#include "pi.h"
#include "storage.h"
#include "lv_port_disp.h"
#include "lv_port_indev.h"
#include "lvgl.h"
#include "main.h"
#include "mode_dispatcher.h"
#include "ui_palette.h"
#include <stdio.h>
#include <stdlib.h>

/*---------------------------------------------------------------------------
 * RTOS objects (extern declarations in app_init.h)
 *--------------------------------------------------------------------------*/
osMessageQueueId_t keypadQueueHandle;
SemaphoreHandle_t  xLVGL_Mutex;
SemaphoreHandle_t  xLVGL_Ready;

static osThreadId_t calcTaskHandle;

/* Set by the calculator task once its screens exist: the next frame drawn
 * is a real one, and the backlight may come on. */
static volatile bool s_ui_built;

/* The FreeRTOS heap, in DTCM (configAPPLICATION_ALLOCATED_HEAP). */
uint8_t ucHeap[configTOTAL_HEAP_SIZE] __attribute__((section(".dtcm")));

#define KEYPAD_QUEUE_LEN   16u
#define CALC_STACK_BYTES   (2048u * 4u)
#define KEYPAD_STACK_BYTES (1024u * 4u) /* Dispatch_HardwareKey redraws the status under the LVGL lock */

void StartCalcCoreTask(void *argument)
{
    (void)argument;
    /* The saved data first: App_UiInit loads it. Without the flash the
     * calculator runs on defaults and can't save. */
    Storage_Init();
    xSemaphoreTake(xLVGL_Ready, portMAX_DELAY);
    App_UiInit();
    s_ui_built = true;
    Token_t token;
    for (;;) {
        if (osMessageQueueGet(keypadQueueHandle, &token, NULL, osWaitForever) == osOK)
            Dispatch_Token(token);
    }
}

void App_RTOS_Init(void)
{
    xLVGL_Mutex = xSemaphoreCreateMutex();
    xLVGL_Ready = xSemaphoreCreateBinary();

    keypadQueueHandle = osMessageQueueNew(KEYPAD_QUEUE_LEN, sizeof(Token_t), NULL);

    static const osThreadAttr_t calc_attr = {
        .name       = "calcCore",
        .stack_size = CALC_STACK_BYTES,
        .priority   = osPriorityNormal,
    };
    calcTaskHandle = osThreadNew(StartCalcCoreTask, NULL, &calc_attr);

    static const osThreadAttr_t keypad_attr = {
        .name       = "keypad",
        .stack_size = KEYPAD_STACK_BYTES,
        .priority   = osPriorityAboveNormal,
    };
    (void)osThreadNew(Keypad_Task, NULL, &keypad_attr);
}

void Power_DisplayBlankAndMessage(void)
{
    /* 1. A full-screen black overlay on top of whatever screen is showing. */
    xSemaphoreTake(xLVGL_Mutex, portMAX_DELAY);
    lv_obj_t *overlay = lv_obj_create(lv_scr_act());
    lv_obj_set_size(overlay, LV_PCT(100), LV_PCT(100));
    lv_obj_set_pos(overlay, 0, 0);
    lv_obj_set_style_bg_color(overlay, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(overlay, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(overlay, 0, 0);
    lv_obj_set_style_pad_all(overlay, 0, 0);
    lv_obj_clear_flag(overlay, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *lbl = lv_label_create(overlay);
    lv_label_set_text(lbl, "Powered off");
    lv_obj_set_style_text_color(lbl, lv_color_hex(COLOR_GREY_DARK), 0);
    lv_obj_align(lbl, LV_ALIGN_CENTER, 0, 0);
    xSemaphoreGive(xLVGL_Mutex);

    /* 2. Let the render loop draw it (GOTCHAS #16: never render from here). */
    osDelay(20);

    /* 3. Drop every token until ON. */
    Token_t tok;
    do {
        osMessageQueueGet(keypadQueueHandle, &tok, NULL, osWaitForever);
    } while (tok != TOKEN_ON);

    /* 4. Remove the overlay; the screens beneath are unchanged. */
    xSemaphoreTake(xLVGL_Mutex, portMAX_DELAY);
    lv_obj_del(overlay);
    lv_obj_invalidate(lv_scr_act());
    xSemaphoreGive(xLVGL_Mutex);
}

void App_DefaultTask_Run(void)
{
    /* printf of doubles needs -u _printf_float (GOTCHAS #2); without it
     * every result would print empty. Stop here rather than show that. */
    char buf[8];
    snprintf(buf, sizeof(buf), "%.2f", 1.5);
    if (buf[0] != '1') Error_Handler();

    /* The charger's start-up rules before anything else on I²C1 (charge
     * current, watchdog, detection, then the input limit: IC_GUIDE §2). */
    Charger_Init();
    Pi_Init(); /* PB0 read before anything drives it (IC_GUIDE §4 rule 1) */

    /* The panel next: reset, init, a black frame. Without it the calculator
     * still runs (keys, saving), drawing nothing. */
    Lcd_Init();

    lv_init();
    lv_tick_set_cb(HAL_GetTick);
    lv_port_disp_init();
    lv_port_indev_init();

    /* The calculator task may now build its screens. */
    xSemaphoreGive(xLVGL_Ready);

    /* Seed the RNG: the tick here varies with start-up timing. */
    srand(HAL_GetTick());

    bool lit = false;
    for (;;) {
        if (xSemaphoreTake(xLVGL_Mutex, portMAX_DELAY) == pdTRUE) {
            lv_timer_handler();
            if (s_ui_built && !lit) lv_refr_now(NULL); /* the first real frame, now */
            xSemaphoreGive(xLVGL_Mutex);
        }
        /* Backlight only once the panel shows that frame, at the level the
         * start-up restored [IC_GUIDE §6 Firmware rule 4]. */
        if (s_ui_built && !lit) {
            if (Lcd_IsPresent()) Backlight_On();
            lit = true;
        }
        Board_Poll();
        Charger_Poll();
        Pi_Poll();
        osDelay(5);
    }
}
