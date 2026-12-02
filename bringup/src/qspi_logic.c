/* qspi_logic.c — see qspi_logic.h. Pure. */
#include "qspi_logic.h"

w25_id_result_t w25_check_jedec(const uint8_t id[3])
{
    /* 9Fh → EFh 40h 18h for -IQ; 70h 18h is an -IM part [IC_GUIDE §5
     * Firmware rule 2]. All 00 or all FF: nothing answering. */
    if ((id[0] == 0xFF && id[1] == 0xFF && id[2] == 0xFF) || (id[0] == 0 && id[1] == 0 && id[2] == 0))
        return W25_ID_NO_ANSWER;
    if (id[0] == W25_JEDEC_MFR && id[1] == W25_JEDEC_TYPE_IQ && id[2] == W25_JEDEC_CAP_16MB) return W25_ID_OK;
    if (id[0] == W25_JEDEC_MFR && id[1] == W25_JEDEC_TYPE_IM && id[2] == W25_JEDEC_CAP_16MB) return W25_ID_IM_PART;
    return W25_ID_WRONG;
}

const char *w25_id_text(w25_id_result_t r)
{
    switch (r) {
    case W25_ID_OK:        return "W25Q128JV-IQ (QE fixed)";
    case W25_ID_IM_PART:   return "W25Q128JV-IM: QE=0 part, not the one on the BOM";
    case W25_ID_NO_ANSWER: return "no answer (all 00/FF)";
    default:               return "unexpected ID";
    }
}

unsigned w25_drv_percent(uint8_t sr3)
{
    static const unsigned pct[4] = { 100, 75, 50, 25 };
    return pct[(sr3 >> W25_SR3_DRV_SHIFT) & 3u];
}

void test_pattern(uint8_t *buf, size_t n, uint32_t seed)
{
    uint32_t x = seed ? seed : 0x9E3779B9u;
    for (size_t i = 0; i < n; i++) {
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        buf[i] = (uint8_t)x;
    }
}

uint8_t quad_io_error_mask(const uint8_t *expect, const uint8_t *got, size_t n)
{
    uint8_t m = 0;
    for (size_t i = 0; i < n; i++) {
        uint8_t d = (uint8_t)(expect[i] ^ got[i]);
        m |= (uint8_t)((d >> 4) | d) & 0x0Fu;
    }
    return m;
}

size_t count_mismatches(const uint8_t *expect, const uint8_t *got, size_t n)
{
    size_t k = 0;
    for (size_t i = 0; i < n; i++) k += (expect[i] != got[i]);
    return k;
}

uint32_t qspi_clock_hz(uint32_t hclk_hz) { return hclk_hz / (QSPI_PRESCALER + 1u); }
