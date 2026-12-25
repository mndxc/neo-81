/**
 * @file    charger.c
 * @brief   See charger.h. Register values from bq25895_regs.c and
 *          charger_logic.c (host-tested); each rule cites IC_GUIDE §2
 *          Firmware or §10 Firmware.
 *
 * One task owns I²C1 once Charger_Init has run the start-up rules: it polls
 * once a second, and at once when INT (PB5) pulses on a status change or a
 * fault [§2 rule 6]; the poll reads REG0C twice (latched, then present) and
 * the status. Other tasks set a flag and, for a refresh or a register read,
 * wait for its answer; they read what it stored without a lock (single
 * words). OTG (PB7) stays low as the .ioc leaves it [§2 rules 5, 9].
 *
 * The poll also runs the temperature guard (thermal.h): charging is off
 * (CHG_CONFIG = 0) while the MCU's sensor says it is too hot or too cold
 * for the cell; the board stays powered from VBUS meanwhile.
 */

#include "charger.h"
#include "bq25895_regs.h"
#include "charger_logic.h"
#include "i2c_timing.h"
#include "thermal.h"
#include "cmsis_os2.h"
#include "main.h"

extern I2C_HandleTypeDef hi2c1;
extern ADC_HandleTypeDef hadc1;

#define BQ_ADDR (0x6Au << 1)
#define I2C_MS  10u
#define POLL_MS 1000u
#define STACK_B (512u * 4u)

/* What the task is asked to do (thread flags). */
#define EV_INT     (1u << 0) /* INT pulsed: poll now */
#define EV_BUS     (1u << 1) /* the USB link changed: the input limit */
#define EV_REFRESH (1u << 2) /* poll now, then answer s_refreshed */
#define EV_REGS    (1u << 3) /* read s_regs, then answer s_regs_done */
#define EV_ALL     (EV_INT | EV_BUS | EV_REFRESH | EV_REGS)
#define ICHG_CODE  BQ_ICHG_BRINGUP_CODE /* 512 mA: "start at 500 mA" until the bench heat check [§2 rule 1] */

static bool               s_present;
static uint32_t           s_iinlim_ma;
static volatile bool      s_vbus_good;
static volatile bool      s_batv_known;
static volatile bool      s_battery_low; /* the warning, with its hysteresis */
static volatile uint32_t  s_batv_mv;
static bool               s_adc_started; /* a one-shot conversion was asked for */
static charger_input_t    s_input;       /* last written; iinlim_ma 0 = not yet */
static volatile cc_adv_t  s_adv;
static volatile usb_bus_t s_bus;
static volatile bool      s_cell_seen;
static int8_t             s_charge_on = -1; /* CHG_CONFIG as last written; -1 = not since the rules */

static osThreadId_t    s_task;
static osSemaphoreId_t s_refreshed, s_regs_done;
static struct {
    uint8_t  first, n;
    uint8_t *out;
    bool     ok;
} s_regs; /* one console read at a time: only the USB task asks */

static bool rd(uint8_t reg, uint8_t *v)
{
    return HAL_I2C_Mem_Read(&hi2c1, BQ_ADDR, reg, I2C_MEMADD_SIZE_8BIT, v, 1, I2C_MS) == HAL_OK;
}

static bool wr(uint8_t reg, uint8_t v)
{
    return HAL_I2C_Mem_Write(&hi2c1, BQ_ADDR, reg, I2C_MEMADD_SIZE_8BIT, &v, 1, I2C_MS) == HAL_OK;
}

static bool rmw(uint8_t reg, uint8_t (*f)(uint8_t, uint32_t), uint32_t arg)
{
    uint8_t v;
    return rd(reg, &v) && wr(reg, f(v, arg));
}

static uint8_t f_ichg(uint8_t v, uint32_t code) { return bq_r04_ichg(v, (uint8_t)code); }
static uint8_t f_wd_off(uint8_t v, uint32_t unused)
{
    (void)unused;
    return bq_r07_watchdog_off(v);
}
static uint8_t f_det_off(uint8_t v, uint32_t unused)
{
    (void)unused;
    return bq_r02_detection_off(v);
}
#define HIZ_FLAG 0x80000000u
static uint8_t f_input(uint8_t v, uint32_t arg)
{
    v = bq_r00_iinlim(v, arg & ~HIZ_FLAG);
    return (uint8_t)((arg & HIZ_FLAG) ? (v | BQ_R00_EN_HIZ) : (v & (uint8_t)~BQ_R00_EN_HIZ));
}
static uint8_t f_charge(uint8_t v, uint32_t on) { return bq_r03_charge(v, on != 0u); }
static uint8_t f_adc_start(uint8_t v, uint32_t unused)
{
    (void)unused;
    return (uint8_t)(bq_r02_detection_off(v) | BQ_R02_CONV_START); /* one-shot [§2 rule 8] */
}

/* One CC pin through ADC1, longest sampling time: the source is Rp ‖ Rd,
 * up to ≈ 5 kΩ [Cross-IC checklist "ADC sources > 1.15 kΩ"]. */
static uint32_t cc_mv(uint32_t channel)
{
    ADC_ChannelConfTypeDef ch = {0};
    ch.Channel                = channel;
    ch.Rank                   = ADC_REGULAR_RANK_1;
    ch.SamplingTime           = ADC_SAMPLETIME_810CYCLES_5;
    ch.SingleDiff             = ADC_SINGLE_ENDED;
    ch.OffsetNumber           = ADC_OFFSET_NONE;
    if (HAL_ADC_ConfigChannel(&hadc1, &ch) != HAL_OK) return 0;
    if (HAL_ADC_Start(&hadc1) != HAL_OK) return 0;
    uint32_t raw = HAL_ADC_PollForConversion(&hadc1, 5) == HAL_OK ? HAL_ADC_GetValue(&hadc1) : 0;
    HAL_ADC_Stop(&hadc1);
    return adc16_to_mv(raw, CHARGER_VDDA_MV);
}

/* Write what the advertisement and the USB link allow, if it changed. */
static void apply_input(void)
{
    charger_input_t in = charger_input(s_adv, s_bus, s_cell_seen);
    if (in.iinlim_ma == s_input.iinlim_ma && in.hiz == s_input.hiz) return;
    if (rmw(0x00, f_input, in.iinlim_ma | (in.hiz ? HIZ_FLAG : 0u))) {
        s_input     = in;
        s_iinlim_ma = in.hiz ? 0u : in.iinlim_ma;
    }
}

/* Follow the advertisement [§10: "only then raise IINLIM"; "follow changes"]. */
static void update_input_limit(void)
{
    s_adv = cc_decode(cc_mv(ADC_CHANNEL_4), cc_mv(ADC_CHANNEL_8));
    apply_input();
}

/* Charging on or off as the temperature guard says, if it changed. */
static void apply_charge(void)
{
    bool on = Thermal_ChargeAllowed();
    if (s_charge_on == (int8_t)on) return;
    if (rmw(0x03, f_charge, on)) s_charge_on = (int8_t)on;
}

/* §2 rules 1–3, in that order: the charge current before anything can
 * raise the input current, the watchdog (whose expiry restores 2.048 A),
 * then detection off. */
static bool apply_rules(void)
{
    s_iinlim_ma = 0;
    s_input     = (charger_input_t){0};
    s_charge_on = -1; /* a watchdog expiry may have restored CHG_CONFIG */
    bool ok     = rmw(0x04, f_ichg, ICHG_CODE) && rmw(0x07, f_wd_off, 0) && rmw(0x02, f_det_off, 0);
    if (ok) update_input_limit();
    return ok;
}

/* The once-a-second work. */
static void poll(void)
{
    /* REG0C twice: the latched faults, then the present state [§2 rule 6].
     * A watchdog fault means the unsafe defaults are back: rules again [rule 2]. */
    uint8_t r0c;
    if (rd(0x0C, &r0c) && (r0c & BQ_R0C_WATCHDOG_FAULT)) apply_rules();
    (void)rd(0x0C, &r0c);

    uint8_t r11, r0e, r02;
    bool    vbus_read = rd(0x11, &r11);
    if (vbus_read) s_vbus_good = (r11 & BQ_R11_VBUS_GD) != 0;
    s_cell_seen = charger_cell_seen(s_cell_seen, vbus_read, s_vbus_good);
    /* The battery voltage only from a conversion that has finished
     * (CONV_START back at 0); before the first one REG0E means nothing. */
    if (s_adc_started && rd(0x02, &r02) && !(r02 & BQ_R02_CONV_START) && rd(0x0E, &r0e)) {
        s_batv_mv    = bq_batv_mv(r0e);
        s_batv_known = true;
    }
    s_battery_low = charger_battery_low(s_battery_low, s_vbus_good, s_batv_known, s_batv_mv);
    s_adc_started = rmw(0x02, f_adc_start, 0); /* next second's reading */
    update_input_limit();
    Thermal_Poll();
    apply_charge();
}

static void charger_task(void *argument)
{
    (void)argument;
    uint32_t last = osKernelGetTickCount();
    for (;;) {
        uint32_t since = osKernelGetTickCount() - last;
        uint32_t ev    = osThreadFlagsWait(EV_ALL, osFlagsWaitAny, since >= POLL_MS ? 0u : POLL_MS - since);
        if (ev & osFlagsError) ev = 0; /* the timeout: the second is up */

        /* The link first: a suspend's HIZ is the one with a deadline. */
        if (ev & EV_BUS) apply_input();
        if (ev & EV_REGS) {
            s_regs.ok = HAL_I2C_Mem_Read(&hi2c1, BQ_ADDR, s_regs.first, I2C_MEMADD_SIZE_8BIT, s_regs.out, s_regs.n,
                                         I2C_MS * s_regs.n) == HAL_OK;
            osSemaphoreRelease(s_regs_done);
        }
        if ((ev & (EV_INT | EV_REFRESH)) || osKernelGetTickCount() - last >= POLL_MS) {
            poll();
            last = osKernelGetTickCount();
        }
        if (ev & EV_REFRESH) osSemaphoreRelease(s_refreshed);
    }
}

bool Charger_Init(void)
{
    /* The host-tested timing (≥ 550 ns data setup on the slow 10 kΩ bus) in
     * place of CubeMX's, which gives 260 ns [§2 Timing "I²C"]. */
    hi2c1.Init.Timing = I2C1_TIMINGR;
    HAL_I2C_Init(&hi2c1);
    HAL_ADCEx_Calibration_Start(&hadc1, ADC_CALIB_OFFSET, ADC_SINGLE_ENDED);
    Thermal_Init();

    uint8_t r14;
    s_present = rd(0x14, &r14) && bq_is_bq25895(r14) && apply_rules();
    if (s_present && !s_task) {
        s_refreshed                      = osSemaphoreNew(1, 0, NULL);
        s_regs_done                      = osSemaphoreNew(1, 0, NULL);
        static const osThreadAttr_t attr = {
            .name       = "charger",
            .stack_size = STACK_B,
            .priority   = osPriorityHigh, /* a suspend's HIZ within 10 ms, whatever else runs */
        };
        s_task = osThreadNew(charger_task, NULL, &attr);
    }
    return s_present;
}

void Charger_IntFromIsr(void)
{
    if (s_task) (void)osThreadFlagsSet(s_task, EV_INT);
}

void Charger_Refresh(void)
{
    if (!s_task) return;
    (void)osThreadFlagsSet(s_task, EV_REFRESH);
    (void)osSemaphoreAcquire(s_refreshed, osWaitForever);
}

void Charger_GetStatus(charger_status_t *st)
{
    *st = (charger_status_t){
        .present    = s_present,
        .vbus_good  = s_vbus_good,
        .cell_seen  = s_cell_seen,
        .batv_known = s_batv_known,
        .adv        = s_adv,
        .bus        = s_bus,
        .input      = s_input,
        .batv_mv    = s_batv_mv,
    };
}

bool Charger_ReadRegs(uint8_t first, uint8_t *out, uint8_t n)
{
    if (!s_task || (first <= 0x0C && first + n > 0x0C)) return false;
    s_regs.first = first;
    s_regs.n     = n;
    s_regs.out   = out;
    (void)osThreadFlagsSet(s_task, EV_REGS);
    /* No timeout: the task writes into out, so this mustn't return first.
     * The HAL's own timeouts end the read. */
    (void)osSemaphoreAcquire(s_regs_done, osWaitForever);
    s_regs.out = NULL;   /* out is the caller's: keep no pointer to it */
    return s_regs.ok;
}

void Charger_SetUsbBus(usb_bus_t bus)
{
    s_bus = bus;
    if (s_task) (void)osThreadFlagsSet(s_task, EV_BUS);
}

bool Charger_UsbAttached(void)
{
    return s_present && (s_vbus_good || s_adv != CC_NONE);
}

bool Charger_PiPowerOk(void)
{
    return s_present && charger_pi_power_ok(s_vbus_good, s_iinlim_ma, s_batv_known, s_batv_mv);
}

bool Charger_SaveAllowed(void)
{
    return charger_save_allowed(s_vbus_good, s_batv_known, s_batv_mv);
}

bool Charger_BatteryLow(void) { return s_battery_low; }
