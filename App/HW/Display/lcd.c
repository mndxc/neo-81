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
 *
 * LVGL draws into the whole frame (s_frame, 150 KB in D2 SRAM). A refresh
 * waits for TE, then sends the changed rectangle in the panel's native row
 * order, in chunks of whole native rows [rule 7]: each chunk is rotated out
 * of the frame into one of two buffers in AXI SRAM (the D-cache cleaned
 * over it), and while the MDMA writes one to the data register [rule 6],
 * the CPU rotates the next into the other. The write outruns the scan
 * (5.8 ms for the whole screen against the panel's 14.3 ms frame), so no
 * refresh tears. Only one transfer runs at a time, and the CPU writes the
 * window commands between transfers, so the bus never interleaves the two.
 * The MPU region doesn't apply to the MDMA; its halfword writes are what
 * the bank wants. The MDMA never reads the frame, so LVGL may draw into it
 * as soon as Lcd_FlushFrame returns.
 *
 * TE: EXTI6 is unmasked only while wait_vblank waits [rule 4].
 */

#include "lcd.h"
#include "lcd_logic.h"
#include "board_irq.h"
#include "cmsis_os2.h"
#include "main.h"

/* A16 is D/CX: command at the bank base, data at A16 = HADDR bit 17. */
#define LCD_CMD (*(volatile uint16_t *)0x60000000u)
#define LCD_DAT (*(volatile uint16_t *)0x60020000u)

/* Which way round the panel sits in the case: checked at first light
 * (bringup "lcd" reports the edge the red bar is at). */
#define LCD_ROTATION LCD_ROT_CCW

#define TE_LINE     LCD_TE_Pin /* EXTI6's bit */
#define TE_WAIT_MS  20u        /* one frame is 14.3 ms at 70 Hz */
#define TE_MAX_MISS 3u
#define DMA_WAIT_MS 10u /* a chunk takes 0.24 ms */
#define CHUNK_PX    (LCD_LOGICAL_W * 10u) /* each MDMA buffer: 13 native rows */

static bool     s_present;
static uint32_t s_sleep_in_tick;

/* TE */
static osSemaphoreId_t s_te;
static bool            s_te_ok;
static unsigned        s_te_misses;

/* MDMA */
static MDMA_HandleTypeDef s_mdma;
static osSemaphoreId_t    s_dma_done;
static volatile bool      s_dma_err;
static bool               s_dma_ok;
static bool               s_dma_on = true; /* the console's "lcd cpu" clears it */
static bool               s_dma_busy; /* a transfer was started and not yet waited for */
static lcd_rect_t         s_dma_rect; /* its native window, to redo it by CPU */
static const uint16_t    *s_dma_src;
static uint16_t           s_buf[2][CHUNK_PX] __attribute__((aligned(32)));
static unsigned           s_next_buf;

/* The frame LVGL draws into. Not zeroed (.ram_d2 is NOLOAD): LVGL's first
 * refresh draws all of it. */
static uint16_t s_frame[LCD_FRAME_PX] __attribute__((section(".ram_d2"), aligned(32)));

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

/* A native window's pixels from RAM, by CPU. */
static void cpu_write_native(lcd_rect_t n, const uint16_t *px)
{
    uint32_t count = (uint32_t)(n.x1 - n.x0 + 1u) * (uint32_t)(n.y1 - n.y0 + 1u);
    set_window(n);
    cmd(0x2C); /* RAMWR */
    for (uint32_t i = 0; i < count; i++)
        dat(px[i]);
    __DSB();
}

static void mdma_done_cb(MDMA_HandleTypeDef *h)
{
    (void)h;
    osSemaphoreRelease(s_dma_done);
}

static void mdma_error_cb(MDMA_HandleTypeDef *h)
{
    (void)h;
    s_dma_err = true;
    osSemaphoreRelease(s_dma_done);
}

void MDMA_IRQHandler(void) { HAL_MDMA_IRQHandler(&s_mdma); }

/* One block from RAM (halfwords, incrementing) to the data register
 * (halfwords, fixed), started by software. */
static bool mdma_setup(void)
{
    __HAL_RCC_MDMA_CLK_ENABLE();
    s_mdma.Instance                      = MDMA_Channel0;
    s_mdma.Init.Request                  = MDMA_REQUEST_SW;
    s_mdma.Init.TransferTriggerMode      = MDMA_BLOCK_TRANSFER;
    s_mdma.Init.Priority                 = MDMA_PRIORITY_HIGH;
    s_mdma.Init.Endianness               = MDMA_LITTLE_ENDIANNESS_PRESERVE;
    s_mdma.Init.SourceInc                = MDMA_SRC_INC_HALFWORD;
    s_mdma.Init.DestinationInc           = MDMA_DEST_INC_DISABLE;
    s_mdma.Init.SourceDataSize           = MDMA_SRC_DATASIZE_HALFWORD;
    s_mdma.Init.DestDataSize             = MDMA_DEST_DATASIZE_HALFWORD;
    s_mdma.Init.DataAlignment            = MDMA_DATAALIGN_PACKENABLE;
    s_mdma.Init.BufferTransferLength     = 128;
    s_mdma.Init.SourceBurst              = MDMA_SOURCE_BURST_SINGLE;
    s_mdma.Init.DestBurst                = MDMA_DEST_BURST_SINGLE;
    s_mdma.Init.SourceBlockAddressOffset = 0;
    s_mdma.Init.DestBlockAddressOffset   = 0;
    if (HAL_MDMA_Init(&s_mdma) != HAL_OK) return false;
    s_mdma.XferCpltCallback  = mdma_done_cb;
    s_mdma.XferErrorCallback = mdma_error_cb;
    HAL_NVIC_SetPriority(MDMA_IRQn, BOARD_IRQ_PRIORITY, 0);
    HAL_NVIC_EnableIRQ(MDMA_IRQn);
    return true;
}

/* Wait for the running transfer, if any. One that never finishes or fails
 * is written again by CPU, and the MDMA isn't used again. */
static void dma_wait(void)
{
    if (!s_dma_busy) return;
    s_dma_busy = false;
    bool done  = osSemaphoreAcquire(s_dma_done, DMA_WAIT_MS) == osOK;
    if (done && !s_dma_err) return;
    if (!done) (void)HAL_MDMA_Abort(&s_mdma);
    s_dma_ok = false;
    cpu_write_native(s_dma_rect, s_dma_src);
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

    /* TE masked until a wait (the .ioc arms EXTI6), and the MDMA. */
    EXTI_D1->IMR1 &= ~TE_LINE;
    if (!s_te) {
        s_te       = osSemaphoreNew(1, 0, NULL);
        s_dma_done = osSemaphoreNew(1, 0, NULL);
        s_dma_ok   = s_te && s_dma_done && mdma_setup();
    }
    s_te_ok = s_te != NULL;
    return true;
}

bool Lcd_IsPresent(void)
{
    return s_present;
}

uint16_t *Lcd_Frame(void) { return s_frame; }

/* A logical rectangle (src its top-left pixel, rows stride pixels apart)
 * to the panel: rotated into the free buffer and sent by MDMA, or by CPU. */
static void send(lcd_rect_t l, const uint16_t *src, unsigned stride)
{
    lcd_rect_t n     = lcd_native_rect(l, LCD_ROTATION);
    uint32_t   count = (uint32_t)(l.x1 - l.x0 + 1u) * (uint32_t)(l.y1 - l.y0 + 1u);

    if (!s_dma_ok || !s_dma_on || count > CHUNK_PX) {
        dma_wait();
        set_window(n);
        cmd(0x2C); /* RAMWR */
        lcd_rotate_copy(src, stride, l, LCD_ROTATION, &LCD_DAT, 0);
        __DSB();
        return;
    }

    /* The other buffer may still be going out; this one is free (each
     * transfer is waited for before the next starts). */
    uint16_t *buf = s_buf[s_next_buf];
    s_next_buf ^= 1u;
    lcd_rotate_copy(src, stride, l, LCD_ROTATION, buf, 1);
    SCB_CleanDCache_by_Addr((uint32_t *)buf, (int32_t)((count * 2u + 31u) & ~31u));

    dma_wait();
    if (!s_dma_ok) { /* it failed just now */
        cpu_write_native(n, buf);
        return;
    }
    set_window(n);
    cmd(0x2C); /* RAMWR */
    __DSB();   /* the commands out before the pixels */
    s_dma_rect = n;
    s_dma_src  = buf;
    s_dma_err  = false;
    (void)osSemaphoreAcquire(s_dma_done, 0); /* nothing stale */
    if (HAL_MDMA_Start_IT(&s_mdma, (uint32_t)buf, (uint32_t)&LCD_DAT, count * 2u, 1) == HAL_OK) {
        s_dma_busy = true;
    } else {
        s_dma_ok = false;
        cpu_write_native(n, buf);
    }
}

/* One chunk of native rows, from the frame. */
static void send_chunk(lcd_rect_t native, void *ctx)
{
    (void)ctx;
    lcd_rect_t l = lcd_logical_rect(native, LCD_ROTATION);
    send(l, &s_frame[l.y0 * LCD_LOGICAL_W + l.x0], LCD_LOGICAL_W);
}

/* Wait (≤ 20 ms) for TE's rising edge, the start of the vertical blank. At
 * once after three misses in a row (no TE: the cable, or a panel that
 * doesn't drive it). */
static void wait_vblank(void)
{
    if (!s_te_ok) return;
    dma_wait(); /* the last refresh's tail, so the new one starts clean */
    (void)osSemaphoreAcquire(s_te, 0);
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    EXTI_D1->PR1 = TE_LINE; /* an edge from before the wait doesn't count */
    EXTI_D1->IMR1 |= TE_LINE;
    __set_PRIMASK(primask);

    bool seen = osSemaphoreAcquire(s_te, TE_WAIT_MS) == osOK;

    __disable_irq();
    EXTI_D1->IMR1 &= ~TE_LINE;
    __set_PRIMASK(primask);
    s_te_misses = seen ? 0u : s_te_misses + 1u;
    if (s_te_misses >= TE_MAX_MISS) s_te_ok = false;
}

void Lcd_FlushFrame(int x0, int y0, int x1, int y1)
{
    if (!s_present) return;
    lcd_rect_t l = {(uint16_t)x0, (uint16_t)y0, (uint16_t)x1, (uint16_t)y1};
    wait_vblank();
    lcd_native_chunks(lcd_native_rect(l, LCD_ROTATION), CHUNK_PX, send_chunk, NULL);
}

void Lcd_TeFromIsr(void)
{
    EXTI_D1->IMR1 &= ~TE_LINE; /* one edge per wait */
    if (s_te) osSemaphoreRelease(s_te);
}

bool Lcd_TeOk(void) { return s_present && s_te_ok; }

bool Lcd_DmaOk(void) { return s_present && s_dma_ok && s_dma_on; }

bool Lcd_UseDma(bool on)
{
    s_dma_on = on; /* the CPU path waits for a transfer still running */
    return Lcd_DmaOk();
}

void Lcd_Sleep(void)
{
    if (!s_present) return;
    dma_wait();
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
