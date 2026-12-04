/**
 * @file    usb.c
 * @brief   See usb.h. TinyUSB (third_party/tinyusb) on OTG_FS, device
 *          only, in its own task, which also runs the console
 *          (console_board.c).
 *
 * CubeMX's MX_USB_OTG_FS_PCD_Init (main.c) does the clock (HSI48, trimmed
 * by the CRS: board_boot.c), the USB supply detector (USB33DEN), the pins
 * and the peripheral clock, and leaves the core soft-disconnected; TinyUSB
 * then resets and owns the core [IC_GUIDE §1 Gotchas "USB supply"].
 *
 * Connection: only while the charger reports a source attached (VBUS good,
 * or a CC pull-up), since a device must not pull D+ up without VBUS and
 * the board has no VBUS sensing [USB2 §7.1.5; IC_GUIDE §10 Firmware].
 * TinyUSB's dcd_init connects at once, so it starts on the first attach.
 *
 * The link state goes to the charger (Charger_SetUsbBus) from TinyUSB's
 * callbacks, which run on this task. While detached they are ignored: an
 * idle bus would otherwise read as a suspend.
 */

#include "usb.h"
#include "app_init.h"
#include "charger.h"
#include "cmsis_os2.h"
#include "console_board.h"
#include "main.h"
#include "tusb.h"

#define USB_STACK_BYTES    (1024u * 4u)
#define USB_POLL_MS        20u /* how soon a detach or attach is acted on */
#define USB_DETACH_WAIT_MS 200u
/* Below configMAX_SYSCALL_INTERRUPT_PRIORITY (5): TinyUSB's interrupt
 * queues events through FreeRTOS's FromISR calls. */
#define USB_IRQ_PRIORITY   6u

static volatile bool s_hold;            /* the off: stay disconnected */
static volatile bool s_detached = true; /* D+ released (this task's view) */
static bool          s_started;

static void set_bus(usb_bus_t bus)
{
    if (!s_detached) Charger_SetUsbBus(bus);
}

void tud_mount_cb(void) { set_bus(USB_BUS_CONFIGURED); }
void tud_umount_cb(void) { set_bus(USB_BUS_UNCONFIGURED); }
void tud_suspend_cb(bool remote_wakeup_en)
{
    (void)remote_wakeup_en;
    set_bus(USB_BUS_SUSPENDED);
}
void tud_resume_cb(void) { set_bus(tud_mounted() ? USB_BUS_CONFIGURED : USB_BUS_UNCONFIGURED); }

/* DFU_DETACH (dfu-util -e), already acknowledged: save, then restart into
 * the ROM bootloader, which enumerates as 0483:df11. */
void tud_dfu_runtime_reboot_to_dfu_cb(void) { App_RequestDfu(); }

void OTG_FS_IRQHandler(void) { tusb_int_handler(BOARD_TUD_RHPORT, true); }

static void connect(void)
{
    if (!s_started) {
        NVIC_SetPriority(OTG_FS_IRQn, USB_IRQ_PRIORITY);
        const tusb_rhport_init_t init = {.role = TUSB_ROLE_DEVICE, .speed = TUSB_SPEED_FULL};
        s_started                     = tusb_rhport_init(BOARD_TUD_RHPORT, &init);
        if (!s_started) return;
    } else {
        tud_connect();
    }
    s_detached = false;
}

static void disconnect(void)
{
    tud_disconnect();
    s_detached = true;
    Charger_SetUsbBus(USB_BUS_UNCONFIGURED);
}

static void usb_task(void *argument)
{
    (void)argument;
    ConsoleBoard_Init();
    for (;;) {
        bool want = !s_hold && Charger_UsbAttached();
        if (want && s_detached) connect();
        else if (!want && !s_detached) disconnect();
        if (s_started) tud_task_ext(USB_POLL_MS, false);
        else osDelay(USB_POLL_MS);
        if (!s_detached) ConsoleBoard_Poll();
    }
}

void Usb_Init(void)
{
    static const osThreadAttr_t attr = {
        .name       = "usb",
        .stack_size = USB_STACK_BYTES,
        .priority   = osPriorityAboveNormal, /* runs during a busy program */
    };
    (void)osThreadNew(usb_task, NULL, &attr);
}

void Usb_Detach(void)
{
    s_hold = true;
    for (uint32_t t = 0; !s_detached && t < USB_DETACH_WAIT_MS; t += 5u)
        osDelay(5);
}

void Usb_Attach(void) { s_hold = false; }
