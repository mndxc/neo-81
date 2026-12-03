/**
 * @file    lcd.c
 * @brief   See lcd.h. Each rule cites IC_GUIDE §8.
 *
 * CubeMX (MX_FMC_Init) sets the FMC pins (AF12, speed medium) and its
 * 80 MHz kernel clock from PLL1Q [Firmware rules 1, 4]. Lcd_Init() then
 * writes the bank's control and timing registers from lcd_logic.c, whose
 * values the host tests check against the panel's limits [rule 2], FMCEN
 * included. The MPU makes the bank Device memory (MPU_Config, region 1)
 * [rule 3].
 */

#include "lcd.h"
#include "lcd_logic.h"
#include "cmsis_os2.h"
#include "main.h"

/* A16 is D/CX: command at the bank base, data at A16 = HADDR bit 17. */
#define LCD_CMD (*(volatile uint16_t *)0x60000000u)
#define LCD_DAT (*(volatile uint16_t *)0x60020000u)

/* Which way round the panel sits in the case: checked at first light
 * (bringup "lcd" reports the edge the red bar is at). */
#define LCD_ROTATION LCD_ROT_CCW

static bool     s_present;
static uint32_t s_sleep_in_tick;

static void cmd(uint8_t c) { LCD_CMD = c; }
static void dat(uint16_t d) { LCD_DAT = d; }

static void set_window(lcd_rect_t n)
{
    cmd(0x2A); /* CASET */
    dat(n.x0 >> 8);
    dat(n.x0 & 0xFFu);
    dat(n.x1 >> 8);
    dat(n.x1 & 0xFFu);
    cmd(0x2B); /* PASET */
    dat(n.y0 >> 8);
    dat(n.y0 & 0xFFu);
    dat(n.y1 >> 8);
    dat(n.y1 & 0xFFu);
}

static void fmc_setup(void)
{
    FMC_Bank1_R->BTCR[1]  = lcd_fmc_btr1();
    FMC_Bank1E_R->BWTR[0] = lcd_fmc_bwtr1();
    FMC_Bank1_R->BTCR[0]  = lcd_fmc_bcr1(); /* FMCEN: the H7's global FMC enable */
    __DSB();
}

/* Wait until at least ms have passed since tick (Sleep In/Out spacing). */
static void wait_since(uint32_t tick, uint32_t ms)
{
    while ((uint32_t)(osKernelGetTickCount() - tick) < ms)
        osDelay(1);
}

bool Lcd_Init(void)
{
    fmc_setup();

    /* Hardware reset at every boot: carrier R1 holds RESX high, so the panel
     * never resets itself [Gotchas "RESX is held high by R1"]. Low ≥ 10 µs
     * (osDelay(2) is at least 1 ms), then 5 ms before any command. */
    __DSB();
    HAL_GPIO_WritePin(LCD_RESX_GPIO_Port, LCD_RESX_Pin, GPIO_PIN_RESET);
    osDelay(2);
    HAL_GPIO_WritePin(LCD_RESX_GPIO_Port, LCD_RESX_Pin, GPIO_PIN_SET);
    uint32_t reset_tick = osKernelGetTickCount();
    osDelay(6);

    /* RDID4: a dummy word, then 00h 93h 41h [rule 5]. */
    uint16_t id[4];
    cmd(0xD3);
    for (int i = 0; i < 4; i++)
        id[i] = LCD_DAT;
    s_present = lcd_id_ok(id);
    if (!s_present) return false;

    for (unsigned i = 0; i < lcd_init_seq_len; i++) {
        cmd(lcd_init_seq[i].cmd);
        for (unsigned k = 0; k < lcd_init_seq[i].n; k++)
            dat(lcd_init_seq[i].p[k]);
    }

    /* Sleep Out no sooner than 120 ms after the reset, then 5 ms. */
    wait_since(reset_tick, 125);
    cmd(0x11);
    osDelay(6);

    /* First frame (black) before Display On, so no stale GRAM shows. */
    set_window((lcd_rect_t){0, 0, LCD_NATIVE_W - 1u, LCD_NATIVE_H - 1u});
    cmd(0x2C);
    for (uint32_t i = 0; i < LCD_NATIVE_W * LCD_NATIVE_H; i++)
        dat(0x0000);
    cmd(0x29); /* Display On */
    __DSB();
    s_sleep_in_tick = osKernelGetTickCount() - 1000u; /* no Sleep In yet */
    return true;
}

bool Lcd_IsPresent(void)
{
    return s_present;
}

void Lcd_Flush(int x0, int y0, int x1, int y1, const uint16_t *pixels)
{
    if (!s_present) return;
    lcd_rect_t l = {(uint16_t)x0, (uint16_t)y0, (uint16_t)x1, (uint16_t)y1};
    set_window(lcd_native_rect(l, LCD_ROTATION));
    cmd(0x2C); /* RAMWR */
    lcd_rotate_copy(pixels, l, LCD_ROTATION, &LCD_DAT, 0);
    __DSB();
}

void Lcd_Sleep(void)
{
    if (!s_present) return;
    cmd(0x28); /* Display Off */
    cmd(0x10); /* Sleep In: blanks, keeps GRAM, takes 120 ms */
    __DSB();
    s_sleep_in_tick = osKernelGetTickCount();
    osDelay(120);
}

void Lcd_Wake(void)
{
    if (!s_present) return;
    wait_since(s_sleep_in_tick, 120);
    cmd(0x11); /* Sleep Out */
    osDelay(6);
    cmd(0x29); /* Display On */
    __DSB();
}
