/**
 * @file    app_init.h
 * @brief   Application start-up on the board: RTOS objects, tasks, the LVGL
 *          render loop. The only App file besides platform_h743.c that uses
 *          FreeRTOS or the HAL directly.
 *
 * main.c (CubeMX) calls Board_EarlyInit() and Board_Init() (board_boot.h),
 * App_RTOS_Init() before osKernelStart(), and App_DefaultTask_Run() as the
 * body of its default task.
 */

#ifndef APP_INIT_H
#define APP_INIT_H

#include <stdbool.h>
#include "cmsis_os2.h"
#include "FreeRTOS.h"
#include "semphr.h"

/** Keypad tokens (Token_t), from the keypad side to the calculator task. */
extern osMessageQueueId_t keypadQueueHandle;

/** Held by whichever task is calling LVGL (Platform_LvglLock). */
extern SemaphoreHandle_t xLVGL_Mutex;

/** Given by the default task once LVGL is initialised. */
extern SemaphoreHandle_t xLVGL_Ready;

/** Calculator task body: builds the UI, then runs every key token. */
void StartCalcCoreTask(void *argument);

/** Every token posted so far has been run (the calculator task is back
 *  waiting for the next). For keys pressed from the USB console. */
bool App_CalcIdle(void);

/** Restart into the ROM bootloader for a firmware update (the host's
 *  DFU_DETACH, or the console's dfu): a running program stops as with ON,
 *  the calculator task saves, the render task turns the Pi and the
 *  backlight off and resets. Any task; acted on within a second. */
void App_RequestDfu(void);

/** Platform_PostToken counts each token it queues, for App_CalcIdle. */
void App_NoteTokenPosted(void);

/** Creates the mutex, semaphore, queue and tasks. Call before osKernelStart(). */
void App_RTOS_Init(void);

/** Body of CubeMX's default task: hardware and LVGL init, then the render loop. */
void App_DefaultTask_Run(void);

#endif /* APP_INIT_H */
