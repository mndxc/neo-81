/**
 * @file    w25q.c
 * @brief   See w25q.h. Each rule cites IC_GUIDE §5 Firmware.
 */

#include "w25q.h"
#include "board_boot.h"
#include "cmsis_os2.h"
#include "main.h"
#include "qspi_logic.h"
#include <string.h>

extern QSPI_HandleTypeDef hqspi;

#define T_OUT HAL_QSPI_TIMEOUT_DEFAULT_VALUE

static QSPI_CommandTypeDef base_cmd(uint8_t instr)
{
    QSPI_CommandTypeDef c;
    memset(&c, 0, sizeof c);
    c.Instruction       = instr;
    c.InstructionMode   = QSPI_INSTRUCTION_1_LINE; /* always an instruction (ES0392 2.7.2, 2.7.3) */
    c.AddressMode       = QSPI_ADDRESS_NONE;
    c.AddressSize       = QSPI_ADDRESS_24_BITS;
    c.AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE;
    c.DataMode          = QSPI_DATA_NONE;
    c.DdrMode           = QSPI_DDR_MODE_DISABLE;
    c.DdrHoldHalfCycle  = QSPI_DDR_HHC_ANALOG_DELAY;
    c.SIOOMode          = QSPI_SIOO_INST_EVERY_CMD;
    return c;
}

static bool instr(uint8_t i)
{
    QSPI_CommandTypeDef c = base_cmd(i);
    return HAL_QSPI_Command(&hqspi, &c, T_OUT) == HAL_OK;
}

static bool read_reg(uint8_t i, uint8_t *out, uint32_t n)
{
    QSPI_CommandTypeDef c = base_cmd(i);
    c.DataMode            = QSPI_DATA_1_LINE;
    c.NbData              = n;
    return HAL_QSPI_Command(&hqspi, &c, T_OUT) == HAL_OK && HAL_QSPI_Receive(&hqspi, out, T_OUT) == HAL_OK;
}

/* Poll Status-1 until BUSY clears. poll_ms 0: spin (page program, 0.4 ms
 * typ), otherwise sleep that long between polls (erase, 45 ms typ). */
static bool wait_ready(uint32_t timeout_ms, uint32_t poll_ms)
{
    uint32_t start = HAL_GetTick();
    for (;;) {
        uint8_t sr1;
        if (!read_reg(0x05, &sr1, 1)) return false;
        if (!(sr1 & W25_SR1_BUSY)) return true;
        if (HAL_GetTick() - start > timeout_ms) return false;
        if (poll_ms) osDelay(poll_ms);
        else Board_DelayUs(50);
    }
}

bool W25q_Boot(void)
{
    /* +3V3 never turns off: the chip may be powered down, erasing or
     * suspended from before an MCU reset [Gotchas "+3V3 never turns off"]. */
    instr(0xAB);           /* release power-down */
    Board_DelayUs(5);      /* ≥ 3 µs */
    wait_ready(2000, 1);   /* a 64 KB erase someone started */
    uint8_t sr2 = 0;
    read_reg(0x35, &sr2, 1);
    if (sr2 & W25_SR2_SUS) {
        instr(0x7A);       /* resume, then wait again */
        wait_ready(2000, 1);
    }
    /* Reset only once BUSY = 0: a reset mid-erase corrupts it. */
    instr(0x66);
    instr(0x99);
    Board_DelayUs(40);     /* ≥ 30 µs */

    uint8_t id[3] = {0};
    if (!read_reg(0x9F, id, 3) || w25_check_jedec(id) != W25_ID_OK) return false;
    return read_reg(0x35, &sr2, 1) && (sr2 & W25_SR2_QE);
}

bool W25q_Read(uint32_t addr, void *buf, uint32_t n)
{
    if (n == 0) return true;
    /* EBh: address and mode byte on 4 lines, M7–M0 = F0h so continuous read
     * never starts, 4 more dummy clocks (6 in all), data on 4 lines [rule 3]. */
    QSPI_CommandTypeDef c = base_cmd(0xEB);
    c.AddressMode         = QSPI_ADDRESS_4_LINES;
    c.Address             = addr;
    c.AlternateByteMode   = QSPI_ALTERNATE_BYTES_4_LINES;
    c.AlternateBytesSize  = QSPI_ALTERNATE_BYTES_8_BITS;
    c.AlternateBytes      = 0xF0;
    c.DummyCycles         = 4;
    c.DataMode            = QSPI_DATA_4_LINES;
    c.NbData              = n;
    return HAL_QSPI_Command(&hqspi, &c, T_OUT) == HAL_OK && HAL_QSPI_Receive(&hqspi, buf, T_OUT) == HAL_OK;
}

bool W25q_Program(uint32_t addr, const void *buf, uint32_t n)
{
    if (n == 0 || n > 256u || (addr & 0xFFu) + n > 256u) return false;
    if (!instr(0x06)) return false; /* Write Enable */
    /* 32h: no dummy cycles on a write (ES0392 2.7.1). */
    QSPI_CommandTypeDef c = base_cmd(0x32);
    c.AddressMode         = QSPI_ADDRESS_1_LINE;
    c.Address             = addr;
    c.DataMode            = QSPI_DATA_4_LINES;
    c.NbData              = n;
    if (HAL_QSPI_Command(&hqspi, &c, T_OUT) != HAL_OK) return false;
    if (HAL_QSPI_Transmit(&hqspi, (uint8_t *)(uintptr_t)buf, T_OUT) != HAL_OK) return false;
    return wait_ready(10, 0); /* 0.4 ms typ, 3 ms max */
}

bool W25q_EraseSector(uint32_t addr)
{
    if (!instr(0x06)) return false;
    QSPI_CommandTypeDef c = base_cmd(0x20);
    c.AddressMode         = QSPI_ADDRESS_1_LINE;
    c.Address             = addr & ~0xFFFu;
    if (HAL_QSPI_Command(&hqspi, &c, T_OUT) != HAL_OK) return false;
    return wait_ready(500, 1); /* 45 ms typ, 400 ms max */
}

void W25q_Sleep(void)
{
    instr(0xB9);
}

void W25q_Wake(void)
{
    instr(0xAB);
    Board_DelayUs(5);
}
