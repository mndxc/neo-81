/**
 * @file    w25q.h
 * @brief   The W25Q128JV-IQ on QUADSPI bank 1, indirect mode. IC_GUIDE §5.
 *
 * CubeMX configures QUADSPI (50 MHz, SSHIFT off, FSIZE 23, CS high 5
 * cycles, pins); Board_Init has run the ES0392 2.7.4 sequence first.
 * Commands: EBh reads, 32h quad page program, 20h sector erase; the status
 * registers are never written [rules 3, 4]. Call from a task: waits use
 * osDelay.
 */

#ifndef W25Q_H
#define W25Q_H

#include <stdbool.h>
#include <stdint.h>

/** The boot sequence for a chip in any state (power-down, mid-erase,
 *  suspended): ABh, BUSY = 0, resume if suspended, 66h + 99h, then the
 *  JEDEC ID and QE. False if it isn't the -IQ part: never erase then
 *  [IC_GUIDE §5 Firmware rule 2]. */
bool W25q_Boot(void);

bool W25q_Read(uint32_t addr, void *buf, uint32_t n);
/** n ≤ 256 bytes within one page. */
bool W25q_Program(uint32_t addr, const void *buf, uint32_t n);
/** The 4 KB sector at addr. */
bool W25q_EraseSector(uint32_t addr);

/** B9h: 1 µA power-down before Stop; W25q_Wake (ABh, 3 µs) after [rule 8]. */
void W25q_Sleep(void);
void W25q_Wake(void);

#endif /* W25Q_H */
