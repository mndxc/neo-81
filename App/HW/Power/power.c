/**
 * @file    power.c
 * @brief   See power.h.
 *
 * Wake sources, as events (WFE), so no interrupt handler is involved:
 * EXTI0 (PA0, the ON key, falling edge) and EXTI19 (the RTC wake-up
 * timer). From Standby: WKUP pin 1 (PA0) and the same RTC timer.
 *
 * The RTC runs only as this timer, from the LSE if it is running when it is
 * first needed, else the LSI; the reset prescalers (127, 255) give about
 * 1 Hz either way, close enough for a 10-minute check.
 */

#include "power.h"
#include "backlight.h"
#include "board_boot.h"
#include "charger.h"
#include "cmsis_os2.h"
#include "keypad_scan.h"
#include "lcd.h"
#include "pi.h"
#include "main.h"
#include "power_logic.h"
#include "storage.h"
#include "usb.h"

void SystemClock_Config(void);       /* main.c */
void PeriphCommonClock_Config(void); /* main.c */

#define EXTI_ON  (1u << 0)
#define EXTI_RTC (1u << 19)

static volatile bool s_off_requested;
static volatile bool s_dfu_requested;

static bool on_low(void)
{
    return HAL_GPIO_ReadPin(KEY_POWER_GPIO_Port, KEY_POWER_Pin) == GPIO_PIN_RESET;
}

/* ON high for ON_RELEASE_MS: 2nd+ON is usually still held when the off
 * starts, and its release bounces [IC_GUIDE §9 Gotchas]. A key that never
 * comes up (a stuck pill) doesn't keep the calculator on: after 5 s the off
 * goes ahead. */
static void wait_on_released(void)
{
    uint32_t high_ms = 0;
    for (uint32_t t = 0; high_ms < ON_RELEASE_MS && t < 5000u; t += 5u) {
        high_ms = on_low() ? 0 : high_ms + 5u;
        osDelay(5);
    }
}

/*---------------------------------------------------------------------------
 * RTC wake-up timer (registers: HAL_RTC isn't enabled in the CubeMX config)
 *--------------------------------------------------------------------------*/

static void rtc_unlock(void)
{
    RTC->WPR = 0xCA;
    RTC->WPR = 0x53;
}

static void rtc_clear_wutf(void)
{
    RTC->ISR = ~(RTC_ISR_WUTF | RTC_ISR_INIT) | (RTC->ISR & RTC_ISR_INIT);
}

/* The RTC's registers (APB clock) and the backup domain (DBP). */
static void rtc_access(void)
{
    __HAL_RCC_RTC_CLK_ENABLE();
    PWR->CR1 |= PWR_CR1_DBP;
    while (!(PWR->CR1 & PWR_CR1_DBP)) {}
}

static void rtc_clock_on(void)
{
    rtc_access();
    uint32_t sel = RCC->BDCR & RCC_BDCR_RTCSEL;
    if (sel == 0) { /* set once per backup-domain reset */
        sel = (RCC->BDCR & RCC_BDCR_LSERDY) ? RCC_BDCR_RTCSEL_0 : RCC_BDCR_RTCSEL_1;
        RCC->BDCR |= sel;
    }
    if (sel == RCC_BDCR_RTCSEL_1) { /* LSI: not kept through a reset */
        RCC->CSR |= RCC_CSR_LSION;
        while (!(RCC->CSR & RCC_CSR_LSIRDY)) {}
    }
    RCC->BDCR |= RCC_BDCR_RTCEN;
}

static void rtc_wakeup_stop(void)
{
    rtc_unlock();
    RTC->CR &= ~(RTC_CR_WUTE | RTC_CR_WUTIE);
    rtc_clear_wutf();
    RTC->WPR     = 0xFF;
    EXTI_D1->PR1 = EXTI_RTC;
}

static void rtc_wakeup_every(uint32_t seconds)
{
    rtc_clock_on();
    rtc_unlock();
    RTC->CR &= ~RTC_CR_WUTE;
    while (!(RTC->ISR & RTC_ISR_WUTWF)) {}
    RTC->WUTR = seconds - 1u;
    MODIFY_REG(RTC->CR, RTC_CR_WUCKSEL, RTC_CR_WUCKSEL_2); /* ck_spre, 1 Hz */
    rtc_clear_wutf();
    RTC->CR |= RTC_CR_WUTIE | RTC_CR_WUTE;
    RTC->WPR = 0xFF;
    EXTI->RTSR1 |= EXTI_RTC;
}

/*---------------------------------------------------------------------------
 * Sleep while idle
 *--------------------------------------------------------------------------*/

/* WFI with interrupts on: an interrupt just before it runs first, and one
 * that readies a task and yields switches away before the WFI. SLEEPDEEP
 * is clear (HAL_PWR_EnterSTOPMode clears it after each Stop), so this is
 * Sleep, not Stop. The RCC's sleep clock enables stay at their reset
 * value, all on, except the OTG_FS ULPI clock, which TinyUSB turns off
 * (dwc2_phy_init): with it on, USB stops in Sleep on the H7. */
void Power_Idle(void)
{
    __DSB();
    __WFI();
    __ISB();
}

/*---------------------------------------------------------------------------
 * Stop and Standby
 *--------------------------------------------------------------------------*/

static void ticks_off(void)
{
    HAL_SuspendTick();
    SysTick->CTRL &= ~(SysTick_CTRL_TICKINT_Msk | SysTick_CTRL_ENABLE_Msk);
    SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk;
}

/* One Stop, with the kernel and interrupts held; returns with the clocks
 * back (SystemClock_Config: Stop wakes on HSI with the PLLs off) and the
 * kernel running again. */
static void stop_once(void)
{
    osKernelLock();
    __disable_irq();
    ticks_off();

    EXTI->FTSR1 |= EXTI_ON;
    EXTI_D1->PR1 = EXTI_ON | EXTI_RTC;
    EXTI_D1->EMR1 |= EXTI_ON | EXTI_RTC;

    HAL_PWREx_ControlStopModeVoltageScaling(PWR_REGULATOR_SVOS_SCALE5);
    HAL_PWREx_EnableFlashPowerDown();
    __SEV(); /* clear the event register, so the WFE below waits */
    __WFE();
    HAL_PWR_EnterSTOPMode(PWR_LOWPOWERREGULATOR_ON, PWR_STOPENTRY_WFE);

    SystemClock_Config();
    PeriphCommonClock_Config();
    EXTI_D1->EMR1 &= ~(EXTI_ON | EXTI_RTC);
    SysTick->CTRL |= SysTick_CTRL_TICKINT_Msk | SysTick_CTRL_ENABLE_Msk;
    HAL_ResumeTick();
    __enable_irq();
    osKernelUnlock();
}

/* Standby with WKUP pin 1 (PA0) armed: falling edge, pull-up, since every
 * other pin floats [IC_GUIDE §9 Firmware rule 3]. Only with ON up: a pin
 * armed while low wakes at once (which, if ON went down just now, is a
 * cold boot: still what the user wants). The RTC timer keeps running and
 * brings the next check. */
static void standby(void)
{
    __disable_irq();
    ticks_off();
    PWR->WKUPEPR = PWR_WKUPEPR_WKUPEN1 | PWR_WKUPEPR_WKUPP1 | PWR_WKUPEPR_WKUPPUPD1_0;
    PWR->WKUPCR  = PWR_WKUPCR_WKUPC1 | PWR_WKUPCR_WKUPC2 | PWR_WKUPCR_WKUPC3 | PWR_WKUPCR_WKUPC4 |
                   PWR_WKUPCR_WKUPC5 | PWR_WKUPCR_WKUPC6;
    rtc_unlock();
    rtc_clear_wutf();
    RTC->WPR = 0xFF;
    PWR->CPUCR |= PWR_CPUCR_CSSF;
    for (unsigned i = 0; i < sizeof NVIC->ICPR / sizeof NVIC->ICPR[0]; i++)
        NVIC->ICPR[i] = 0xFFFFFFFFu;
    for (;;)
        HAL_PWR_EnterSTANDBYMode(); /* a pending interrupt can make WFI fall through */
}

/*---------------------------------------------------------------------------
 * The off
 *--------------------------------------------------------------------------*/

static void off_sequence(void)
{
    wait_on_released();
    Keypad_IgnoreOnUntilReleased(); /* the wake-up press isn't an [ON] */

    /* USB first: the host sees an unplug, not a device that stops
     * answering, and a Default port's limit drops back to 100 mA [§10]. */
    Usb_Detach();

    /* Backlight, panel (120 ms Sleep In), flash: §6, §8, §5 rule 8. The
     * keypad task is between scans, so its rows are released: no current
     * through the column pull-ups. */
    Backlight_Off();
    Lcd_Sleep();
    Storage_Sleep();
    rtc_wakeup_every(OFF_CHECK_S);

    off_state_t st;
    off_begin(&st);
    for (;;) {
        stop_once();
        bool timer = (RTC->ISR & RTC_ISR_WUTF) != 0;
        if (timer) {
            rtc_unlock();
            rtc_clear_wutf();
            RTC->WPR = 0xFF;
        }
        bool pressed = false;
        if (on_low()) {
            osDelay(ON_PRESS_MS); /* debounce: the carbon pill, or noise on KEY_POWER */
            pressed = on_low();
        }
        off_action_t a = off_wake(&st, pressed, timer);
        if (a == OFF_RESUME) break;
        if (a == OFF_CHECK_THEN_STOP || a == OFF_CHECK_THEN_STANDBY) Charger_Refresh();
        if (a == OFF_CHECK_THEN_STANDBY && !on_low()) standby();
    }

    rtc_wakeup_stop();
    Storage_Wake();
    Lcd_Wake(); /* no redraw: GRAM kept the screen */
    Backlight_On();
    Usb_Attach();
}

void Power_Boot(void)
{
    rtc_access();
    bool rtc_set_up = (RCC->BDCR & RCC_BDCR_RTCSEL) != 0; /* not before the first off */
    if (!rtc_set_up) return;
    rtc_clock_on(); /* the LSI, if that is the RTC's clock, is off after a reset */
    bool from_standby = (PWR->CPUCR & PWR_CPUCR_SBF) != 0;
    bool timer        = (RTC->ISR & RTC_ISR_WUTF) != 0;
    bool pin          = (PWR->WKUPFR & PWR_WKUPFR_WKUPF1) != 0;
    if (boot_kind(from_standby, timer, pin, on_low()) == BOOT_TIMER_CHECK) {
        /* Nothing lights: the panel stays in reset, the flash in
         * power-down (the calculator task waits for the panel before it
         * touches the flash). */
        Charger_Init();
        standby();
    }
    rtc_wakeup_stop();
    PWR->WKUPCR = PWR_WKUPCR_WKUPC1;
    PWR->CPUCR |= PWR_CPUCR_CSSF;
}

void Power_Off(void)
{
    s_off_requested = true;
    while (s_off_requested)
        osDelay(10);
}

bool Power_OffPending(void) { return s_off_requested; }

void Power_RestartToDfu(void)
{
    s_dfu_requested = true;
    for (;;)
        osDelay(1000);
}

/* A Pi running in DFU could capture the bootloader on USART2 [IC_GUIDE §1
 * Gotchas "USB DFU"]: ask it off and wait for pi.c to finish (it forces
 * PB0 low after 30 s). */
static void restart_to_dfu_step(void)
{
    static bool asked;
    if (!asked) {
        Pi_Request(false);
        asked = true;
    }
    if (Pi_IsOn()) return;
    Usb_Detach();
    Backlight_Off();
    Board_RestartToDfu();
}

void Power_Poll(void)
{
    if (s_dfu_requested) restart_to_dfu_step();
    if (!s_off_requested) return;
    off_sequence();
    s_off_requested = false;
}
