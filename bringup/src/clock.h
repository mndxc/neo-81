/* clock.h — power, clocks, LSE, CRS and MPU set-up; status for "info". */
#ifndef CLOCK_H
#define CLOCK_H

#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint16_t rev_id, dev_id;
    const char *rev_name;
    uint8_t bootloader_version;     /* byte at 0x1FF1E7FE */
    uint8_t lsedrv;                 /* value chosen */
    uint8_t lsedrv_written;         /* value read back from RCC_BDCR */
    uint32_t pwr_cr3_before, pwr_cr3_after;
    uint32_t sysclk_hz;
    bool actvos_ok, vos_ok, hse_ok, pll_ok, sysclk_on_pll;
    bool usb33rdy, hsi48_ok;
    bool lse_ok, lse_wanted_for_crs, lse_wait_timed_out;
    uint32_t lse_ready_ms;
    bool crs_running, crs_on_lse;
} clock_status_t;

extern clock_status_t g_clock;

void clock_init(void);
bool clock_wait_lse_for_usb(uint32_t timeout_ms);
void clock_poll(void);
void mpu_init(void);
uint32_t clock_crs_trim(void);
uint32_t clock_crs_isr(void);

#endif
