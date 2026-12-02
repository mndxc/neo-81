/* tusb_config.h — TinyUSB: one CDC-ACM serial port on OTG_FS (PA11/PA12). */
#ifndef TUSB_CONFIG_H
#define TUSB_CONFIG_H

#define CFG_TUSB_MCU            OPT_MCU_STM32H7
#define CFG_TUSB_OS             OPT_OS_NONE
#define CFG_TUSB_DEBUG          0

#define CFG_TUD_ENABLED         1
#define CFG_TUD_MAX_SPEED       OPT_MODE_FULL_SPEED

/* OTG_FS (the PA11/PA12 core, USB2_OTG_FS) is TinyUSB's rhport 0 on STM32. */
#define BOARD_TUD_RHPORT        0

/* No VBUS sensing: VBUS detect would use PA9, the debug UART; the device
 * forces B-valid instead. "USB present" comes from the charger's VBUS_GD
 * [IC_GUIDE §1 Gotchas "VBUS sensing", Firmware rule 3; §10 Firmware]. */
#define CFG_TUD_VBUS_DETECT_HW  0

/* Slave (FIFO) mode, no DMA, D-cache off: nothing to keep coherent. */
#define CFG_TUD_DWC2_DMA_ENABLE 0

#define CFG_TUSB_MEM_SECTION
#define CFG_TUSB_MEM_ALIGN      __attribute__((aligned(4)))

#define CFG_TUD_ENDPOINT0_SIZE  64

#define CFG_TUD_CDC             1
#define CFG_TUD_MSC             0
#define CFG_TUD_HID             0
#define CFG_TUD_MIDI            0
#define CFG_TUD_VENDOR          0

#define CFG_TUD_CDC_RX_BUFSIZE  256
#define CFG_TUD_CDC_TX_BUFSIZE  2048
#define CFG_TUD_CDC_EP_BUFSIZE  64

#endif
