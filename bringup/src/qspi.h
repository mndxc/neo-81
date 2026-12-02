/* qspi.h — program 6: W25Q128JV over QUADSPI. */
#ifndef QSPI_H
#define QSPI_H

#include <stdint.h>
#include <stdbool.h>
#include "qspi_logic.h"

typedef struct {
    uint8_t jedec[3], sr1, sr2, sr3;
    w25_id_result_t id;
    bool busy_cleared, was_suspended;
} qspi_info_t;

bool qspi_boot(qspi_info_t *info);     /* IC_GUIDE §5 Firmware rule 2 */
void qspi_print_info(const qspi_info_t *info);
bool qspi_test(void);                  /* erase/program/verify the last sector */

#endif
