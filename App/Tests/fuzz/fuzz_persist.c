/**
 * @file    fuzz_persist.c
 * @brief   Fuzz target: any bytes as a saved-state block.
 *
 * Persist_Validate must reject every block that is not exactly what
 * Persist_Save would have written, and must never read past the block.
 * The input is copied into a block-sized buffer (short inputs leave the
 * rest as erased FLASH, 0xFF), so truncated saves are covered too.
 */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "persist.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static PersistBlock_t block;
    memset(&block, 0xFF, sizeof(block));
    memcpy(&block, data, size < sizeof(block) ? size : sizeof(block));

    bool ok       = Persist_Validate(&block);
    bool expected = block.magic == PERSIST_MAGIC &&
                    block.version == PERSIST_VERSION &&
                    block.checksum == Persist_Checksum(&block);
    if (ok != expected) abort();
    return 0;
}
