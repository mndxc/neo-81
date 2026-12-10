/**
 * @file    thermal.c
 * @brief   See thermal.h. ADC3 glue for thermal_logic.c.
 *
 * ADC3 isn't in the .ioc: it is set up here, like USART2 in pi.c. The
 * sensor (ADC3_INP18) and VREFINT (INP19) are on ADC3 only on the H743
 * [ST-DS §3.18]. Its kernel clock is the one MX_ADC1_Init chose (ADCSEL
 * is shared by all three ADCs); DIV2 keeps it ≤ 32 MHz. The longest
 * sampling time is ≥ 25 µs, past the sensor's 9 µs minimum [ST-DS T92].
 *
 * TS_CAL2's temperature: the datasheet (DS12110 Rev 7, T93 and T191)
 * says 110 °C for both revisions; ST's HAL (TEMPSENSOR_CAL2_TEMP) says
 * 130 °C on revision V. The HAL's value is used: if the datasheet is
 * right, it reads ≈ 4 °C high at 45 °C, so the guard trips early, never
 * late. The bench test settles it (THERMAL.md "Measuring it").
 */

#include "thermal.h"
#include "main.h"
#include "thermal_logic.h"

static ADC_HandleTypeDef s_adc;
static bool              s_ready;
static thermal_cal_t     s_cal;
static thermal_guard_t   s_guard = {true};
static volatile bool     s_known;
static volatile int32_t  s_die_c10;
static volatile uint32_t s_vdda_mv;

static bool convert(uint32_t channel, uint32_t *raw)
{
    ADC_ChannelConfTypeDef ch = {0};
    ch.Channel                = channel;
    ch.Rank                   = ADC_REGULAR_RANK_1;
    ch.SamplingTime           = ADC_SAMPLETIME_810CYCLES_5;
    ch.SingleDiff             = ADC_SINGLE_ENDED;
    ch.OffsetNumber           = ADC_OFFSET_NONE;
    if (HAL_ADC_ConfigChannel(&s_adc, &ch) != HAL_OK || HAL_ADC_Start(&s_adc) != HAL_OK) return false;
    bool ok = HAL_ADC_PollForConversion(&s_adc, 5) == HAL_OK;
    if (ok) *raw = HAL_ADC_GetValue(&s_adc);
    HAL_ADC_Stop(&s_adc);
    return ok;
}

void Thermal_Init(void)
{
    s_cal = (thermal_cal_t){
        .ts_cal1     = *TEMPSENSOR_CAL1_ADDR,
        .ts_cal2     = *TEMPSENSOR_CAL2_ADDR,
        .cal2_temp_c = TEMPSENSOR_CAL2_TEMP,
        .vrefint_cal = *VREFINT_CAL_ADDR,
    };
    if (!thermal_cal_ok(&s_cal)) return;

    __HAL_RCC_ADC3_CLK_ENABLE();
    s_adc.Instance                      = ADC3;
    s_adc.Init.ClockPrescaler           = ADC_CLOCK_ASYNC_DIV2;
    s_adc.Init.Resolution               = ADC_RESOLUTION_16B;
    s_adc.Init.ScanConvMode             = ADC_SCAN_DISABLE;
    s_adc.Init.EOCSelection             = ADC_EOC_SINGLE_CONV;
    s_adc.Init.LowPowerAutoWait         = DISABLE;
    s_adc.Init.ContinuousConvMode       = DISABLE;
    s_adc.Init.NbrOfConversion          = 1;
    s_adc.Init.DiscontinuousConvMode    = DISABLE;
    s_adc.Init.ExternalTrigConv         = ADC_SOFTWARE_START;
    s_adc.Init.ExternalTrigConvEdge     = ADC_EXTERNALTRIGCONVEDGE_NONE;
    s_adc.Init.ConversionDataManagement = ADC_CONVERSIONDATA_DR;
    s_adc.Init.Overrun                  = ADC_OVR_DATA_OVERWRITTEN;
    s_adc.Init.LeftBitShift             = ADC_LEFTBITSHIFT_NONE;
    s_adc.Init.OversamplingMode         = DISABLE;
    s_ready                             = HAL_ADC_Init(&s_adc) == HAL_OK &&
                                          HAL_ADCEx_Calibration_Start(&s_adc, ADC_CALIB_OFFSET_LINEARITY, ADC_SINGLE_ENDED) == HAL_OK;
}

void Thermal_Poll(void)
{
    uint32_t ts, vref;
    if (!s_ready || !convert(ADC_CHANNEL_VREFINT, &vref) || !convert(ADC_CHANNEL_TEMPSENSOR, &ts) || vref == 0u)
        return; /* keep the last decision */
    int32_t die = thermal_die_c10(ts, vref, &s_cal);
    thermal_guard_step(&s_guard, die - THERMAL_DIE_OFFSET_C10);
    s_die_c10 = die;
    s_vdda_mv = thermal_vdda_mv(vref, s_cal.vrefint_cal);
    s_known   = true;
}

bool Thermal_ChargeAllowed(void) { return s_guard.charge_ok; }

bool Thermal_Last(int32_t *die_c10, uint32_t *vdda_mv)
{
    if (!s_known) return false;
    *die_c10 = s_die_c10;
    *vdda_mv = s_vdda_mv;
    return true;
}
