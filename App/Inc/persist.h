/**
 * @file    persist.h
 * @brief   Persistent FLASH storage for calculator state.
 *
 * Saves/loads variables A-Z, ANS, MODE settings, graph equations, RANGE
 * parameters, ZOOM factors, matrices, parametric equations, and STAT data
 * to STM32F429 FLASH sector 11 (0x080E0000, 128 KB).  State survives
 * power-off.  Save is triggered by 2nd+ON.
 *
 * FLASH mechanics and state packaging both live in persist.c.
 * The public entry points are Persist_BuildBlock / Persist_ApplyBlock.
 *
 * Layout: PersistBlock_t uses five typed sub-structs (GraphPersist_t,
 * StatPersist_t, MatrixPersist_t, PrgmPersist_t, ModePersist_t) plus
 * per-section version fields.  Future feature bumps increment only the
 * relevant sub-version; the migration path in Persist_Load() handles each
 * section independently.
 */

#ifndef PERSIST_H
#define PERSIST_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#ifndef HOST_TEST
#  include "stm32f4xx_hal.h"
#endif
#include "app_common.h"    /* GRAPH_NUM_PARAM */
#include "calc_engine.h"   /* CalcMatrix_t, CALC_MATRIX_MAX_DIM */

/*---------------------------------------------------------------------------
 * Flash target
 *---------------------------------------------------------------------------*/

#define PERSIST_MAGIC       0xCA1CC0DEU   /* Marker — "calc code" */
#define PERSIST_VERSION     10U           /* v10: numbers stored as double, CRC-32 checksum */

/* Per-section versions — increment when the corresponding sub-struct layout changes.
 * Future Persist_Load() migration paths key on these independently of PERSIST_VERSION. */
#define GRAPH_PERSIST_VERSION    1U
#define STAT_PERSIST_VERSION     1U
#define MATRIX_PERSIST_VERSION   1U
#define PRGM_PERSIST_VERSION     1U
#define MODE_PERSIST_VERSION     1U
#define PERSIST_FLASH_ADDR  0x080E0000U   /* Sector 11, 128 KB, unused by firmware */
#ifndef HOST_TEST
#  define PERSIST_SECTOR    FLASH_SECTOR_11
#endif
/* STM32F429 sector map (12 sectors per bank):
 *   Sectors 0-3:  16 KB each  (0x08000000 - 0x0800FFFF)
 *   Sector  4:    64 KB       (0x08010000 - 0x0801FFFF)
 *   Sectors 5-11: 128 KB each (0x08020000 - 0x080FFFFF)
 * Firmware (~820 KB as of 2026-04-28) ends at ~0x080C84xx, inside Sector 10.
 * Linker FLASH region is capped at 896 KB (sectors 0-10) so overflow is caught
 * at link time; Sector 11 (0x080E0000) is reserved for persist. */

/*---------------------------------------------------------------------------
 * Sub-structs — one per subsystem; independently versioned
 *---------------------------------------------------------------------------*/

/**
 * @brief Graph subsystem: Y= equations, RANGE, ZOOM factors, parametric
 *        equations, T range, and Y= enable flags.
 *        graph_state.active is NOT saved — always boot with graph hidden.
 */
typedef struct {
    double    zoom_x_fact;
    double    zoom_y_fact;
    char     equations[4][64]; /* Y1–Y4 strings */
    uint8_t  enabled[4]; /* Y= enable flags */
    double    x_min;
    double    x_max;
    double    y_min;
    double    y_max;
    double    x_scl;
    double    y_scl;
    double    x_res;
    char     param_x[GRAPH_NUM_PARAM][64]; /* X(t) strings */
    char     param_y[GRAPH_NUM_PARAM][64]; /* Y(t) strings */
    uint8_t  param_enabled[GRAPH_NUM_PARAM]; /* pair enable flags */
    uint8_t  param_mode; /* 0=function, 1=parametric */
    double    t_min;
    double    t_max;
    double    t_step;
} GraphPersist_t;

/**
 * @brief Statistics data list — up to STAT_MAX_POINTS (x, y) pairs.
 */
typedef struct {
    double    list_x[STAT_MAX_POINTS];
    double    list_y[STAT_MAX_POINTS];
    uint8_t  list_len;
    uint8_t  _pad[3]; /* word alignment */
} StatPersist_t;

/**
 * @brief Matrix dimensions and cell data for [A], [B], [C].
 *        ANS matrix (index 3) is transient and not saved.
 */
typedef struct {
    uint8_t  rows[3]; /* row counts for [A][B][C] */
    uint8_t  cols[3]; /* col counts for [A][B][C] */
    uint8_t  _pad[2]; /* word alignment */
    double    data[3][CALC_MATRIX_MAX_DIM * CALC_MATRIX_MAX_DIM];
} MatrixPersist_t;

/**
 * @brief Program subsystem — reserved; programs live in a separate FLASH
 *        sector managed by prgm_exec.c and are not persisted here.
 */
typedef struct {
    uint32_t _reserved;
} PrgmPersist_t;

/**
 * @brief MODE screen committed selections and grid toggle.
 *        calc_decimal_mode and angle_degrees are re-derived from committed[]
 *        on load via Calc_SetDecimalMode / Calc_SetAngleDegrees.
 */
typedef struct {
    uint8_t  committed[8]; /* MODE screen rows 0–7 */
    uint8_t  grid_on;
    uint8_t  _pad[3]; /* word alignment */
} ModePersist_t;

/*---------------------------------------------------------------------------
 * Saved state block
 *---------------------------------------------------------------------------*/

/**
 * @brief The saved state, written verbatim to FLASH.
 *
 * Header: magic and version are checked on load; a blank, stale or corrupt
 * block is ignored and the calculator keeps its defaults. The per-section
 * versions leave room for migrating one section without the others.
 *
 * checksum is a CRC-32 of every byte before it. The block is always built
 * from a zeroed buffer (Persist_BuildBlock, Persist_Reset), so padding bytes
 * are deterministic.
 */
typedef struct {
    uint32_t        magic;
    uint16_t        version;
    uint16_t        graph_ver;
    uint16_t        stat_ver;
    uint16_t        matrix_ver;
    uint16_t        prgm_ver;
    uint16_t        mode_ver;
    GraphPersist_t  graph;
    StatPersist_t   stat;
    MatrixPersist_t matrix;
    PrgmPersist_t   prgm;
    ModePersist_t   mode;
    double          calc_variables[27]; /* [0–25] = A–Z, [26] = θ */
    double          ans;
    uint32_t        checksum;           /* CRC-32 of all preceding bytes */
    uint32_t        _pad;               /* keeps the size a multiple of 8 with no implicit tail padding */
} PersistBlock_t;

_Static_assert(offsetof(PersistBlock_t, checksum) + 8 == sizeof(PersistBlock_t),
               "checksum must be the last word before the explicit tail pad");
_Static_assert(sizeof(PersistBlock_t) % 8 == 0,
               "PersistBlock_t is written in 32-bit words and holds doubles");

/*---------------------------------------------------------------------------
 * Public API
 *---------------------------------------------------------------------------*/

/**
 * @brief  CRC-32 (IEEE 802.3, reflected, polynomial 0xEDB88320) of a buffer.
 *         Persist_Crc32("123456789", 9) == 0xCBF43926.
 */
uint32_t Persist_Crc32(const void *data, size_t len);

/** @brief CRC-32 of every byte of the block before its checksum field. */
uint32_t Persist_Checksum(const PersistBlock_t *b);

/**
 * @brief  Validate magic, version, and checksum of an in-memory block.
 * @return true  if all three fields match expected values.
 * @return false if the block is blank, stale, or corrupt.
 *
 * Host-compatible — does not read from FLASH.
 */
bool Persist_Validate(const PersistBlock_t *b);

#ifndef HOST_TEST
/**
 * @brief  Read saved state from FLASH sector 10.
 * @return The block in FLASH if magic, version and checksum pass; NULL if the
 *         sector is blank or corrupt (keep the defaults).
 *
 * Pure memory-mapped read — safe to call from any context.
 */
const PersistBlock_t *Persist_Load(void);

/**
 * @brief  Stamp the header and checksum into the block, then erase the
 *         persist sector and write the block to FLASH.
 * @param  block  State to persist, in RAM. Modified in place (header and
 *                checksum); not copied, to keep the calling task's stack small.
 * @return true if the magic word reads back.
 *
 * Runs erase and write routines from RAM (.RamFunc) to avoid AHB stall
 * while FLASH is busy on this single-bank device.
 */
bool Persist_Save(PersistBlock_t *block);
#endif /* HOST_TEST */

/**
 * @brief  Snapshot all saveable calculator state into *out (zeroed first).
 *         Not available in HOST_TEST builds. Pass the result to Persist_Save().
 */
void Persist_BuildBlock(PersistBlock_t *out);

/**
 * @brief  Restore calculator state from a previously loaded block.
 *         Implemented in persist.c.  Not available in HOST_TEST builds.
 */
void Persist_ApplyBlock(const PersistBlock_t *block);

/**
 * @brief  Factory-reset all calculator state.
 *
 * Applies guidebook p. 1-28 "Results of Resetting":
 *   - All variables A–Z, θ, ANS set to 0
 *   - All matrix values zeroed; all matrix dimensions set to 6×6
 *   - All Y= equations and parametric equations erased
 *   - RANGE set to standard defaults (x=[-10,10], y=[-10,10], scl=1, res=1)
 *   - MODE set to factory defaults (Normal, Float, Radian, Function, …)
 *   - Zoom factors set to 4
 *   - STAT data erased
 *   Caller is responsible for calling Prgm_Init()+Prgm_Save() to erase programs,
 *   and srand(0) to reset the rand seed.
 *   Must be called from RAM (calls Persist_Save internally).
 */
void Persist_Reset(void);

#endif /* PERSIST_H */
