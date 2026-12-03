/* qspi_logic.h — W25Q128 ID/status decode and test-pattern checks (pure,
 * host-tested). Used by App/HW/Storage/w25q.c and by bringup/.
 * Command and bit meanings from the Winbond W25Q128JV datasheet (Rev J), via
 * IC_GUIDE §5. */
#ifndef QSPI_LOGIC_H
#define QSPI_LOGIC_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define W25_JEDEC_MFR      0xEFu
#define W25_JEDEC_TYPE_IQ  0x40u     /* -IQ / -IN: QE fixed at 1 */
#define W25_JEDEC_TYPE_IM  0x70u     /* -IM: QE = 0, different ID: wrong part */
#define W25_JEDEC_CAP_16MB 0x18u

#define W25_SR1_BUSY      0x01u
#define W25_SR1_WEL       0x02u
#define W25_SR2_QE        0x02u
#define W25_SR2_SUS       0x80u
#define W25_SR3_DRV_SHIFT 5

typedef enum { W25_ID_OK,
               W25_ID_IM_PART,
               W25_ID_NO_ANSWER,
               W25_ID_WRONG } w25_id_result_t;

w25_id_result_t w25_check_jedec(const uint8_t id[3]);
const char     *w25_id_text(w25_id_result_t r);
/* DRV1:0 = 11 → 25 % output drive, the -IQ default [IC_GUIDE §5 Parts U5]. */
unsigned w25_drv_percent(uint8_t sr3);

/* Fills buf with a pseudo-random pattern (xorshift32 from seed). */
void test_pattern(uint8_t *buf, size_t n, uint32_t seed);
/* Which IO lines showed errors in a quad transfer: bit k = IOk.
 * Byte = high nibble then low nibble; in each nibble bit k travelled on IOk. */
uint8_t quad_io_error_mask(const uint8_t *expect, const uint8_t *got, size_t n);
size_t  count_mismatches(const uint8_t *expect, const uint8_t *got, size_t n);

/* QUADSPI register values used by qspi.c (RM0433 QUADSPI_CR/DCR). */
#define QSPI_PRESCALER 3u     /* 200 MHz HCLK3 / (3 + 1) = 50 MHz */
#define QSPI_FSIZE     23u    /* 2^(23 + 1) = 16 MB */
#define QSPI_CSHT      4u     /* CS high ≥ CSHT + 1 = 5 cycles = 100 ns ≥ 50 ns */
uint32_t qspi_clock_hz(uint32_t hclk_hz);

#endif
