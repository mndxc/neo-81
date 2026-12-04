/**
 * @file    usb_descriptors.c
 * @brief   The calculator's USB descriptors: one CDC-ACM serial port (the
 *          console) and a DFU runtime interface (dfu-util -e restarts the
 *          board into the ROM bootloader). Called by TinyUSB.
 *
 * VID:PID 1209:0001 is pid.codes' shared test ID, as bring-up uses: fine
 * for a device with no driver of its own (the host's CDC driver). A PID of
 * our own is a ROADMAP item for when others build the board.
 */

#include <string.h>
#include "stm32h7xx.h"
#include "tusb.h"

#define USB_VID 0x1209
#define USB_PID 0x0001

static const tusb_desc_device_t desc_device = {
    .bLength            = sizeof(tusb_desc_device_t),
    .bDescriptorType    = TUSB_DESC_DEVICE,
    .bcdUSB             = 0x0200,
    .bDeviceClass       = TUSB_CLASS_MISC, /* IAD for CDC */
    .bDeviceSubClass    = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol    = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0    = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor           = USB_VID,
    .idProduct          = USB_PID,
    .bcdDevice          = 0x0200,
    .iManufacturer      = 1,
    .iProduct           = 2,
    .iSerialNumber      = 3,
    .bNumConfigurations = 1,
};

const uint8_t *tud_descriptor_device_cb(void) { return (const uint8_t *)&desc_device; }

enum { ITF_NUM_CDC = 0,
       ITF_NUM_CDC_DATA,
       ITF_NUM_DFU_RT,
       ITF_NUM_TOTAL };
#define EPNUM_CDC_NOTIF  0x81
#define EPNUM_CDC_OUT    0x02
#define EPNUM_CDC_IN     0x82
#define CONFIG_TOTAL_LEN (TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN + TUD_DFU_RT_DESC_LEN)

/* Will-detach: the board resets itself after DFU_DETACH, the host needn't
 * reset the bus. The ROM's own DFU descriptors take over from there. */
#define DFU_RT_ATTR   (DFU_ATTR_WILL_DETACH | DFU_ATTR_CAN_DOWNLOAD | DFU_ATTR_CAN_UPLOAD)
#define DFU_DETACH_MS 1000u /* the calculator saves first: up to ≈ 1 s */

/* bMaxPower 500 mA: what a Default port grants once configured; the
 * charger raises its limit to it on mount [IC_GUIDE §10 Firmware]. */
static const uint8_t desc_configuration[] = {
    TUD_CONFIG_DESCRIPTOR(1, ITF_NUM_TOTAL, 0, CONFIG_TOTAL_LEN, 0x00, 500),
    TUD_CDC_DESCRIPTOR(ITF_NUM_CDC, 4, EPNUM_CDC_NOTIF, 8, EPNUM_CDC_OUT, EPNUM_CDC_IN, 64),
    TUD_DFU_RT_DESCRIPTOR(ITF_NUM_DFU_RT, 5, DFU_RT_ATTR, DFU_DETACH_MS, 2048),
};

const uint8_t *tud_descriptor_configuration_cb(uint8_t index)
{
    (void)index;
    return desc_configuration;
}

static const char *const string_desc[] = {
    NULL,             /* 0: language, below */
    "Neo-81",         /* 1: manufacturer */
    "Neo-81",         /* 2: product */
    NULL,             /* 3: serial = the MCU's unique ID */
    "Neo-81 console", /* 4: CDC interface */
    "Neo-81 update",  /* 5: DFU runtime interface */
};

static uint16_t desc_str[32 + 1];

const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t langid)
{
    (void)langid;
    size_t n;
    if (index == 0) {
        desc_str[1] = 0x0409;
        n           = 1;
    } else if (index == 3) {
        /* The 96-bit unique ID as 24 hex digits. */
        static const char              hex[] = "0123456789ABCDEF";
        const volatile uint32_t *const uid   = (const volatile uint32_t *)UID_BASE;
        n                                    = 0;
        for (int w = 0; w < 3; w++)
            for (int sh = 28; sh >= 0; sh -= 4)
                desc_str[1 + n++] = (uint16_t)hex[(uid[w] >> sh) & 0xFu];
    } else {
        if (index >= sizeof string_desc / sizeof string_desc[0]) return NULL;
        const char *s = string_desc[index];
        n             = strlen(s);
        if (n > 32) n = 32;
        for (size_t i = 0; i < n; i++)
            desc_str[1 + i] = (uint16_t)s[i];
    }
    desc_str[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2 * n + 2));
    return desc_str;
}
