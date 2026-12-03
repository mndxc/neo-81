/**
 * @file    crc32.h
 * @brief   CRC-32 (IEEE 802.3: reflected, polynomial 0xEDB88320), the
 *          checksum on every block of saved data.
 */

#ifndef CRC32_H
#define CRC32_H

#include <stddef.h>
#include <stdint.h>

/** CRC-32 of len bytes. Check value: Crc32_Compute("123456789", 9) == 0xCBF43926. */
uint32_t Crc32_Compute(const void *data, size_t len);

#endif /* CRC32_H */
