/**
 * @file    pi.c
 * @brief   See pi.h. PB0 and USART2 glue for pi_logic.c.
 *
 * USART2 isn't in the .ioc: it is brought up here only while the Pi is on,
 * and PA2/PA3 go back to analog when it is off, so the TX pin never feeds
 * an unpowered Pi [IC_GUIDE §4 Firmware, ROADMAP "Before the Pi goes in"].
 */

#include "pi.h"
#include "charger.h"
#include "main.h"
#include "pi_logic.h"

#define POLL_MS 10u

static UART_HandleTypeDef s_uart;
static pi_t               s_pi;
static bool               s_uart_open;
static volatile bool      s_want_on, s_want_off;
static uint32_t           s_last;
static pb0_mode_t         s_pb0 = PB0_INPUT;

static void uart_pins(bool on)
{
    GPIO_InitTypeDef g = {0};
    g.Pin              = PI_TXD_Pin | PI_RXD_Pin;
    if (on) {
        g.Mode      = GPIO_MODE_AF_PP;
        g.Pull      = GPIO_PULLUP; /* RX idles high even before the Pi drives it */
        g.Speed     = GPIO_SPEED_FREQ_LOW;
        g.Alternate = GPIO_AF7_USART2;
    } else {
        g.Mode = GPIO_MODE_ANALOG;
        g.Pull = GPIO_NOPULL;
    }
    HAL_GPIO_Init(PI_TXD_GPIO_Port, &g);
}

static void uart_set(bool on)
{
    if (on == s_uart_open) return;
    if (on) {
        __HAL_RCC_USART2_CLK_ENABLE();
        uart_pins(true);
        s_uart.Instance          = USART2;
        s_uart.Init.BaudRate     = 115200;
        s_uart.Init.WordLength   = UART_WORDLENGTH_8B;
        s_uart.Init.StopBits     = UART_STOPBITS_1;
        s_uart.Init.Parity       = UART_PARITY_NONE;
        s_uart.Init.Mode         = UART_MODE_TX_RX;
        s_uart.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
        s_uart.Init.OverSampling = UART_OVERSAMPLING_16;
        HAL_UART_Init(&s_uart);
    } else {
        HAL_UART_DeInit(&s_uart);
        uart_pins(false);
        __HAL_RCC_USART2_CLK_DISABLE();
    }
    s_uart_open = on;
}

static void pb0_set(pb0_mode_t m)
{
    if (m == s_pb0) return;
    GPIO_InitTypeDef g = {0};
    g.Pin              = PI_EN_Pin;
    g.Pull             = GPIO_NOPULL; /* R14 holds EN low when nothing drives it */
    g.Speed            = GPIO_SPEED_FREQ_LOW;
    if (m == PB0_INPUT) {
        g.Mode = GPIO_MODE_INPUT;
    } else {
        HAL_GPIO_WritePin(PI_EN_GPIO_Port, PI_EN_Pin, m == PB0_HIGH ? GPIO_PIN_SET : GPIO_PIN_RESET);
        g.Mode = GPIO_MODE_OUTPUT_PP;
    }
    HAL_GPIO_Init(PI_EN_GPIO_Port, &g);
    s_pb0 = m;
}

/* Anything received counts as "the Pi is up" (the boot handshake). */
static bool heard(void)
{
    if (!s_uart_open || !__HAL_UART_GET_FLAG(&s_uart, UART_FLAG_RXNE)) {
        if (s_uart_open) __HAL_UART_CLEAR_FLAG(&s_uart, UART_CLEAR_OREF | UART_CLEAR_FEF | UART_CLEAR_NEF);
        return false;
    }
    (void)s_uart.Instance->RDR;
    return true;
}

void Pi_Init(void)
{
    /* PB0 is an input from MX_GPIO_Init: read before driving [rule 1]. */
    pi_boot(&s_pi, HAL_GPIO_ReadPin(PI_EN_GPIO_Port, PI_EN_Pin) == GPIO_PIN_SET);
    uart_set(s_pi.state == PI_RUNNING);
    s_last = HAL_GetTick();
}

void Pi_Request(bool on)
{
    s_want_on  = on;
    s_want_off = !on;
}

void Pi_Poll(void)
{
    uint32_t now = HAL_GetTick();
    if (now - s_last < POLL_MS) return;
    pi_inputs_t in = {
        .en_high     = HAL_GPIO_ReadPin(PI_EN_GPIO_Port, PI_EN_Pin) == GPIO_PIN_SET,
        .heard       = heard(),
        .power_ok    = Charger_PiPowerOk(),
        .low_battery = !Charger_SaveAllowed(),
        .want_on     = s_want_on,
        .want_off    = s_want_off,
    };
    pi_outputs_t out = pi_step(&s_pi, &in, now - s_last);
    s_last           = now;

    if (out.send_shutdown && s_uart_open) {
        static const char msg[] = "shutdown\n";
        HAL_UART_Transmit(&s_uart, (const uint8_t *)msg, sizeof msg - 1u, 20);
    }
    pb0_set(out.pb0);
    uart_set(out.uart_on);
    /* A request is used up once acted on: a Pi that halts by itself stays
     * off, and one started stays on until asked off. */
    if (s_pi.state == PI_STARTING) s_want_on = false;
    if (s_pi.state == PI_OFF) s_want_off = false;
}

bool Pi_IsOn(void)
{
    return s_pi.state != PI_OFF;
}
