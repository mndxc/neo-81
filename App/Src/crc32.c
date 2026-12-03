/**
 * @file    crc32.c
 * @brief   CRC-32, bit by bit: small, and fast enough for a few KB at save time.
 */

#include "crc32.h"

uint32_t Crc32_Compute(const void *data, size_t len)
{
    const uint8_t *p   = (const uint8_t *)data;
    uint32_t       crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        crc ^= p[i];
        for (int bit = 0; bit < 8; bit++)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}
