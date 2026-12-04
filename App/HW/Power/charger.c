/**
 * @file    charger.c
 * @brief   See charger.h. Register values from bq25895_regs.c and
 *          charger_logic.c (host-tested); each rule cites IC_GUIDE §2
 *          Firmware or §10 Firmware.
 *
 * The INT line (PB5) isn't used yet: the 1 s poll reads REG0C (twice, latched
 * then present) and the status itself. OTG (PB7) stays low as the .ioc
 * leaves it [§2 rules 5, 9].
 *
 * Two tasks use it: the render task (Init, Poll, Refresh) and the USB task
 * (Charger_SetUsbBus, which must reach HIZ within a USB suspend's 10 ms),
 * so every I²C transaction holds s_lock.
 */

#include "charger.h"
#include "bq25895_regs.h"
#include "charger_logic.h"
#include "i2c_timing.h"
#include "main.h"
#include "FreeRTOS.h"
#include "semphr.h"

extern I2C_HandleTypeDef hi2c1;
extern ADC_HandleTypeDef hadc1;

#define BQ_ADDR   (0x6Au << 1)
#define I2C_MS    10u
#define POLL_MS   1000u
#define ICHG_CODE BQ_ICHG_BRINGUP_CODE /* 512 mA: "start at 500 mA" until the bench heat check [§2 rule 1] */

static bool               s_present;
static uint32_t           s_last_poll;
static uint32_t           s_iinlim_ma;
static volatile bool      s_vbus_good;
static volatile bool      s_batv_known;
static volatile uint32_t  s_batv_mv;
static bool               s_adc_started; /* a one-shot conversion was asked for */
static charger_input_t    s_input;       /* last written; iinlim_ma 0 = not yet */
static volatile cc_adv_t  s_adv;
static volatile usb_bus_t s_bus;
static volatile bool      s_cell_seen;
static SemaphoreHandle_t  s_lock;
static StaticSemaphore_t  s_lock_buf;

static void lock(void) { xSemaphoreTake(s_lock, portMAX_DELAY); }
static void unlock(void) { xSemaphoreGive(s_lock); }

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

/* §2 rules 1–3, in that order: the charge current before anything can
 * raise the input current, the watchdog (whose expiry restores 2.048 A),
 * then detection off. */
static bool apply_rules(void)
{
    s_iinlim_ma = 0;
    s_input     = (charger_input_t){0};
    bool ok     = rmw(0x04, f_ichg, ICHG_CODE) && rmw(0x07, f_wd_off, 0) && rmw(0x02, f_det_off, 0);
    if (ok) update_input_limit();
    return ok;
}

bool Charger_Init(void)
{
    /* The host-tested timing (≥ 550 ns data setup on the slow 10 kΩ bus) in
     * place of CubeMX's, which gives 260 ns [§2 Timing "I²C"]. */
    if (!s_lock) s_lock = xSemaphoreCreateMutexStatic(&s_lock_buf);
    lock();
    hi2c1.Init.Timing = I2C1_TIMINGR;
    HAL_I2C_Init(&hi2c1);
    HAL_ADCEx_Calibration_Start(&hadc1, ADC_CALIB_OFFSET, ADC_SINGLE_ENDED);

    uint8_t r14;
    s_present   = rd(0x14, &r14) && bq_is_bq25895(r14) && apply_rules();
    s_last_poll = HAL_GetTick();
    unlock();
    return s_present;
}

void Charger_Poll(void)
{
    if (!s_present || HAL_GetTick() - s_last_poll < POLL_MS) return;
    Charger_Refresh();
}

void Charger_Refresh(void)
{
    if (!s_present) return;
    lock();
    s_last_poll = HAL_GetTick();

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
    s_adc_started = rmw(0x02, f_adc_start, 0); /* next second's reading */
    update_input_limit();
    unlock();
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
    if (!s_present || (first <= 0x0C && first + n > 0x0C)) return false;
    lock();
    bool ok = HAL_I2C_Mem_Read(&hi2c1, BQ_ADDR, first, I2C_MEMADD_SIZE_8BIT, out, n, I2C_MS * n) == HAL_OK;
    unlock();
    return ok;
}

void Charger_SetUsbBus(usb_bus_t bus)
{
    s_bus = bus;
    if (!s_present) return;
    lock();
    apply_input();
    unlock();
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
