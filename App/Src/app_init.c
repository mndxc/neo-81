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
 *   usb          (1024 words)          TinyUSB (usb.c), from Usb_Init; above
 *                                      normal, so the host is answered meanwhile
 *   charger      (512 words)           the only user of I²C1 (charger.c), from
 *                                      Charger_Init; high, for a suspend's 10 ms
 *
 * The low-power off (power.c) runs on this render task: the calculator task
 * asks (Platform_PowerOff) and waits. APD: five minutes without a key.
 *
 * Start-up order for the screen: panel init and a black frame (Lcd_Init),
 * the calculator builds its screens and restores the saved brightness, the
 * first real frame is drawn, then the backlight comes on.
 */

#include "app_init.h"
#include "app_common.h"
#include "backlight.h"
#include "board_irq.h"
#include "board_boot.h"
#include "calculator_core.h"
#include "charger.h"
#include "keypad_scan.h"
#include "lcd.h"
#include "pi.h"
#include "power.h"
#include "power_logic.h"
#include "storage.h"
#include "usb.h"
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

/* Tokens queued and tokens run: equal when the calculator task is idle. */
static volatile uint32_t s_tokens_posted;
static volatile uint32_t s_tokens_done;
static volatile bool     s_dfu_requested;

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
    /* The panel first (a boot that is only a charger check while off never
     * gets past this, and leaves the flash asleep), then the saved data:
     * App_UiInit loads it. Without the flash the calculator runs on
     * defaults and can't save. */
    xSemaphoreTake(xLVGL_Ready, portMAX_DELAY);
    Storage_Init();
    App_UiInit();
    s_ui_built = true;
    Token_t  token;
    uint32_t last_key = osKernelGetTickCount();
    for (;;) {
        if (osMessageQueueGet(keypadQueueHandle, &token, NULL, 1000u) == osOK) {
            Dispatch_Token(token);
            s_tokens_done = s_tokens_done + 1u; /* this task only */
            last_key      = osKernelGetTickCount();
        }
        if (s_dfu_requested) {
            Dispatch_SaveAll();
            Power_RestartToDfu(); /* never returns */
        } else if (apd_due(osKernelGetTickCount() - last_key, Calc_GetMode() == MODE_PRGM_RUNNING)) {
            Dispatch_AutoPowerDown(); /* returns once ON has woken it */
            last_key = osKernelGetTickCount();
        }
    }
}

void App_RequestDfu(void)
{
    s_dfu_requested = true;
    Calc_PressOn(); /* breaks a running program; nothing otherwise */
}

void App_NoteTokenPosted(void)
{
    __atomic_fetch_add(&s_tokens_posted, 1u, __ATOMIC_SEQ_CST); /* keypad and calculator tasks */
}

bool App_CalcIdle(void)
{
    return s_tokens_done == s_tokens_posted;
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

void App_DefaultTask_Run(void)
{
    /* printf of doubles needs -u _printf_float (GOTCHAS #2); without it
     * every result would print empty. Stop here rather than show that. */
    char buf[8];
    snprintf(buf, sizeof(buf), "%.2f", 1.5);
    if (buf[0] != '1') Error_Handler();

    /* A wake-up that was only the off's charger check ends here, back in
     * Standby; otherwise the off's timer is stopped [power.c]. */
    Power_Boot();

    /* The charger's start-up rules before anything else on I²C1 (charge
     * current, watchdog, detection, then the input limit: IC_GUIDE §2). */
    Charger_Init();
    Pi_Init(); /* PB0 read before anything drives it (IC_GUIDE §4 rule 1) */
    Usb_Init(); /* connects once the charger has seen a source */

    /* The panel next: reset, init, a black frame. Without it the calculator
     * still runs (keys, saving), drawing nothing. */
    Lcd_Init();
    Board_IrqInit(); /* the charger's INT and the panel's TE */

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
        Pi_Poll();
        Power_Poll();
        osDelay(5);
    }
}
