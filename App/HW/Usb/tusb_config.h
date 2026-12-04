/**
 * @file    tusb_config.h
 * @brief   TinyUSB for the calculator: one device on OTG_FS (PA11/PA12),
 *          full speed, under FreeRTOS. Bring-up has its own (no OS).
 */

#ifndef TUSB_CONFIG_H
#define TUSB_CONFIG_H

#define CFG_TUSB_MCU   OPT_MCU_STM32H7
#define CFG_TUSB_OS    OPT_OS_FREERTOS
#define CFG_TUSB_DEBUG 0

/* osal_freertos.h uses pdTICKS_TO_MS, which CubeMX's FreeRTOS (10.6.2)
 * doesn't define. Same meaning as in later FreeRTOS. */
#ifndef pdTICKS_TO_MS
#define pdTICKS_TO_MS(xTicks) ((uint32_t)(((uint64_t)(xTicks) * 1000u) / configTICK_RATE_HZ))
#endif

#define CFG_TUD_ENABLED   1
#define CFG_TUD_MAX_SPEED OPT_MODE_FULL_SPEED

/* OTG_FS (USB2_OTG_FS) is TinyUSB's rhport 0 on STM32. */
#define BOARD_TUD_RHPORT 0

/* No VBUS sensing: VBUS detect would use PA9, the debug UART. The core
 * forces B-valid; usb.c connects only while the charger sees a source
 * [IC_GUIDE §1 Gotchas "VBUS sensing"; §10 Firmware]. */
#define CFG_TUD_VBUS_DETECT_HW 0

/* Slave (FIFO) mode: the CPU copies every packet, so the D-cache has
 * nothing to keep coherent. */
#define CFG_TUD_DWC2_DMA_ENABLE 0

#define CFG_TUSB_MEM_SECTION
#define CFG_TUSB_MEM_ALIGN __attribute__((aligned(4)))

#define CFG_TUD_ENDPOINT0_SIZE 64

#define CFG_TUD_CDC         1
#define CFG_TUD_MSC         0
#define CFG_TUD_HID         0
#define CFG_TUD_MIDI        0
#define CFG_TUD_VENDOR      0
#define CFG_TUD_DFU_RUNTIME 1 /* dfu-util -e: restart into the ROM bootloader */

#define CFG_TUD_CDC_RX_BUFSIZE 256
#define CFG_TUD_CDC_TX_BUFSIZE 2048
#define CFG_TUD_CDC_EP_BUFSIZE 64

#endif /* TUSB_CONFIG_H */
