/**
 * @file    persist.c
 * @brief   FLASH erase/write and state load/save for persistent storage.
 *
 * All routines that touch FLASH (erase, write, Persist_Save) carry
 * __attribute__((section(".RamFunc"))) so they execute from RAM during
 * the AHB bus stall caused by single-bank FLASH programming on STM32F429.
 *
 * Persist_Load is a plain memory-mapped read and needs no special placement.
 */

#include "persist.h"
#include "ui_brightness.h"
#include "crc32.h"
#include "platform.h"
#include <string.h>
#include "calc_engine.h"
#include "calc_state.h"
#include "ui_mode.h"          /* UiMode_GetCommittedArray, UiMode_RestoreCommittedArray, MODE_ROW_COUNT */
#include "graph.h"            /* Graph_GetState, Graph_Set*, Graph_GetEquationBuf, … */
#include "graph_ui_range.h"   /* ZoomFactors_GetX, ZoomFactors_Set */
#include "ui_stat.h"          /* Stat_GetData, Stat_GetResults, Stat_SetData */

/* The saved variables are copied whole to and from the engine's: the two
 * arrays must stay the same size (a change is a new PERSIST_VERSION). */
_Static_assert(sizeof(((PersistBlock_t *)0)->calc_variables) == CALC_VAR_COUNT * sizeof(double),
               "PersistBlock_t.calc_variables must match the engine's CALC_VAR_COUNT");

uint32_t Persist_Checksum(const PersistBlock_t *b)
{
    return Crc32_Compute(b, offsetof(PersistBlock_t, checksum));
}

/**
 * @brief  Validate magic, version, and checksum of an in-memory block.
 *
 * Does not read from FLASH — works on any PersistBlock_t in RAM.
 * Suitable for host-side round-trip testing.
 */
bool Persist_Validate(const PersistBlock_t *b)
{
    if (b->magic != PERSIST_MAGIC) return false;
    if (b->version != PERSIST_VERSION) return false;
    if (Persist_Checksum(b) != b->checksum) return false;
    return true;
}

/*---------------------------------------------------------------------------
 * Build helpers — snapshot each subsystem into an out block
 *---------------------------------------------------------------------------*/

static void build_graph_state(PersistBlock_t *out)
{
    const GraphState_t *gs = Graph_GetState();
    out->graph.zoom_x_fact = ZoomFactors_GetX();
    out->graph.zoom_y_fact = ZoomFactors_GetY();
    for (int i = 0; i < GRAPH_NUM_EQ; i++) {
        memcpy(out->graph.equations[i], Graph_GetEquationBuf((uint8_t)i), GRAPH_EQUATION_BUF_LEN);
        out->graph.enabled[i] = gs->enabled[i] ? 1u : 0u;
    }
    out->graph.x_min  = gs->x_min;
    out->graph.x_max  = gs->x_max;
    out->graph.y_min  = gs->y_min;
    out->graph.y_max  = gs->y_max;
    out->graph.x_scl  = gs->x_scl;
    out->graph.y_scl  = gs->y_scl;
    out->graph.x_res  = gs->x_res;
    out->mode.grid_on = gs->grid_on ? 1u : 0u;
    for (int i = 0; i < GRAPH_NUM_PARAM; i++) {
        memcpy(out->graph.param_x[i], Graph_GetParamEquationXBuf((uint8_t)i), GRAPH_EQUATION_BUF_LEN);
        memcpy(out->graph.param_y[i], Graph_GetParamEquationYBuf((uint8_t)i), GRAPH_EQUATION_BUF_LEN);
        out->graph.param_enabled[i] = gs->param_enabled[i] ? 1u : 0u;
    }
    out->graph.param_mode = gs->param_mode ? 1u : 0u;
    out->graph.t_min      = gs->t_min;
    out->graph.t_max      = gs->t_max;
    out->graph.t_step     = gs->t_step;
}

static void build_matrix_state(PersistBlock_t *out)
{
    for (int m = 0; m < 3; m++) {
        out->matrix.rows[m] = CalcState_Get()->matrices[m].rows;
        out->matrix.cols[m] = CalcState_Get()->matrices[m].cols;
        memcpy(out->matrix.data[m], CalcState_Get()->matrices[m].data,
               CALC_MATRIX_MAX_DIM * CALC_MATRIX_MAX_DIM * sizeof(double));
    }
}

static void build_stat_state(PersistBlock_t *out)
{
    const StatData_t *sd = Stat_GetData();
    memcpy(out->stat.list_x, sd->list_x, STAT_MAX_POINTS * sizeof(double));
    memcpy(out->stat.list_y, sd->list_y, STAT_MAX_POINTS * sizeof(double));
    out->stat.list_len = sd->list_len;
}

/*---------------------------------------------------------------------------
 * Apply helpers — restore each subsystem from a loaded block
 *---------------------------------------------------------------------------*/

static void apply_graph_state(const PersistBlock_t *block)
{
    ZoomFactors_Set(block->graph.zoom_x_fact, block->graph.zoom_y_fact);
    for (int i = 0; i < GRAPH_NUM_EQ; i++) {
        memcpy(Graph_GetEquationBuf((uint8_t)i), block->graph.equations[i], GRAPH_EQUATION_BUF_LEN);
        Graph_SetEquationEnabled((uint8_t)i, (block->graph.enabled[i] != 0));
    }
    Graph_SetWindow(block->graph.x_min, block->graph.x_max,
                    block->graph.y_min, block->graph.y_max,
                    block->graph.x_scl, block->graph.y_scl, block->graph.x_res);
    Graph_SetGridOn(block->mode.grid_on != 0);
    Graph_SetConnectedMode(block->mode.committed[4] == 0);
    Graph_SetSequentialMode(block->mode.committed[5] == 0);
    Graph_SetPolarDisplay(block->mode.committed[7] == 1);
    for (int i = 0; i < GRAPH_NUM_PARAM; i++) {
        char *px = Graph_GetParamEquationXBuf((uint8_t)i);
        memcpy(px, block->graph.param_x[i], GRAPH_EQUATION_BUF_LEN);
        px[GRAPH_EQUATION_BUF_LEN - 1] = '\0';
        char *py                       = Graph_GetParamEquationYBuf((uint8_t)i);
        memcpy(py, block->graph.param_y[i], GRAPH_EQUATION_BUF_LEN);
        py[GRAPH_EQUATION_BUF_LEN - 1] = '\0';
        Graph_SetParamEnabled((uint8_t)i, (block->graph.param_enabled[i] != 0));
    }
    Graph_SetParamMode(block->graph.param_mode != 0);
    Graph_SetParamWindow(block->graph.t_min, block->graph.t_max,
                         (block->graph.t_step > 0.0) ? block->graph.t_step : 0.1309);
    UiMode_SetRow(3, (block->graph.param_mode != 0) ? 1u : 0u);
}

static void apply_matrix_state(const PersistBlock_t *block)
{
    for (int m = 0; m < 3; m++) {
        uint8_t rows                      = block->matrix.rows[m];
        uint8_t cols                      = block->matrix.cols[m];
        CalcState_Get()->matrices[m].rows = (rows >= 1 && rows <= CALC_MATRIX_MAX_DIM) ? rows : 3;
        CalcState_Get()->matrices[m].cols = (cols >= 1 && cols <= CALC_MATRIX_MAX_DIM) ? cols : 3;
        memcpy(CalcState_Get()->matrices[m].data, block->matrix.data[m],
               CALC_MATRIX_MAX_DIM * CALC_MATRIX_MAX_DIM * sizeof(double));
    }
}

static void apply_stat_state(const PersistBlock_t *block)
{
    StatData_t sd;
    memcpy(sd.list_x, block->stat.list_x, STAT_MAX_POINTS * sizeof(double));
    memcpy(sd.list_y, block->stat.list_y, STAT_MAX_POINTS * sizeof(double));
    sd.list_len = (block->stat.list_len <= STAT_MAX_POINTS)
                      ? block->stat.list_len
                      : 0u;
    Stat_SetData(&sd);
}

/*---------------------------------------------------------------------------
 * Public API
 *---------------------------------------------------------------------------*/

/**
 * @brief  Stamp header and checksum, then save the block (PLATFORM_STORE_STATE).
 *
 * The block is modified in place, not copied: it is several KB, and the
 * calling task's stack is 8 KB.
 *
 */
bool Persist_Save(PersistBlock_t *block)
{
    block->magic      = PERSIST_MAGIC;
    block->version    = PERSIST_VERSION;
    block->graph_ver  = GRAPH_PERSIST_VERSION;
    block->stat_ver   = STAT_PERSIST_VERSION;
    block->matrix_ver = MATRIX_PERSIST_VERSION;
    block->prgm_ver   = PRGM_PERSIST_VERSION;
    block->mode_ver   = MODE_PERSIST_VERSION;
    block->checksum   = Persist_Checksum(block);

    return Platform_StoreWrite(PLATFORM_STORE_STATE, block, sizeof(*block));
}

/**
 * @brief  Find valid saved state in the persist sector.
 *
 * Validates magic, version, and checksum in place and returns a pointer into
 * storage, so the block is never copied. NULL on blank (0xFF) or corrupt
 * storage: the caller keeps its defaults.
 */
const PersistBlock_t *Persist_Load(void)
{
    const PersistBlock_t *stored = Platform_StoreRead(PLATFORM_STORE_STATE);
    return Persist_Validate(stored) ? stored : NULL;
}

/**
 * @brief  Snapshot all saveable calculator state into a new block.
 *
 * Reads every module's state through its public accessors (Graph_GetState,
 * CalcState_Get, Stat_GetData...), never through globals.
 *
 * graph_state.active is intentionally excluded — always boot with graph hidden.
 */
void Persist_BuildBlock(PersistBlock_t *out)
{
    memset(out, 0, sizeof(*out));

    memcpy(out->calc_variables, CalcState_Get()->vars, sizeof(out->calc_variables));
    out->ans = CalcState_Get()->ans;

    out->graph_ver  = GRAPH_PERSIST_VERSION;
    out->stat_ver   = STAT_PERSIST_VERSION;
    out->matrix_ver = MATRIX_PERSIST_VERSION;
    out->prgm_ver   = PRGM_PERSIST_VERSION;
    out->mode_ver   = MODE_PERSIST_VERSION;

    UiMode_GetCommittedArray(out->mode.committed, MODE_ROW_COUNT);
    out->mode.brightness = (uint8_t)(Brightness_Get() + 1u);
    build_graph_state(out);
    build_matrix_state(out);
    build_stat_state(out);
}

/**
 * @brief  Restore calculator state from a previously loaded block.
 *
 * Re-derives angle_degrees, calc_decimal_mode, and MODE screen cursor from
 * the restored mode.committed block so behaviour is consistent with ENTER on MODE.
 */
void Persist_ApplyBlock(const PersistBlock_t *block)
{
    memcpy(CalcState_Get()->vars, block->calc_variables, sizeof(block->calc_variables));
    CalcState_SetAnsValue(block->ans);
    UiMode_RestoreCommittedArray(block->mode.committed, MODE_ROW_COUNT);

    /* Re-derive state computed from mode.committed */
    CalcState_Get()->notation     = (uint8_t)(block->mode.committed[0]);
    CalcState_Get()->decimal_mode = (uint8_t)(block->mode.committed[1]);
    CalcState_Get()->degrees      = block->mode.committed[2] == 1;

    /* RESET sets the contrast to its default (guidebook p. 1-28). */
    uint8_t b = block->mode.brightness;
    Brightness_Set(b >= 1u && b <= BRIGHTNESS_LEVELS ? (uint8_t)(b - 1u) : BRIGHTNESS_DEFAULT);

    apply_graph_state(block);
    apply_matrix_state(block);
    apply_stat_state(block);
}

/**
 * @brief  Factory-reset all calculator state (guidebook p. 1-28).
 *
 * Builds a default-valued block, applies it in-memory, then saves to FLASH.
 * The caller must separately call Prgm_Init()+Prgm_Save() and srand(0).
 */
void Persist_Reset(void)
{
    static PersistBlock_t block;   /* ~4 KB: static, not on the task stack */
    memset(&block, 0, sizeof(block));

    /* RANGE: standard defaults (guidebook p. 1-28, p. 3-2) */
    block.graph.x_min  = -10.0;
    block.graph.x_max  = 10.0;
    block.graph.y_min  = -10.0;
    block.graph.y_max  = 10.0;
    block.graph.x_scl  = 1.0;
    block.graph.y_scl  = 1.0;
    block.graph.x_res  = 1.0;
    block.graph.t_min  = 0.0;
    block.graph.t_max  = 2.0 * CALC_PI_VALUE;   /* 2π, guidebook p. 4-5 */
    block.graph.t_step = CALC_PI_VALUE / 30.0;  /* π/30 */

    /* Zoom factors: 4 (guidebook p. 1-28) */
    block.graph.zoom_x_fact = 4.0;
    block.graph.zoom_y_fact = 4.0;

    /* Matrix dimensions: 6×6 (guidebook p. 1-28) */
    for (int m = 0; m < 3; m++) {
        block.matrix.rows[m] = CALC_MATRIX_MAX_DIM;
        block.matrix.cols[m] = CALC_MATRIX_MAX_DIM;
    }

    /* All other fields (variables, equations, stat, mode) remain zeroed:
     * – CalcState_Get()->vars[27] = 0  → A–Z, θ all zero
     * – ans = 0
     * – mode_committed[8] = 0  → all row-0: Normal/Float/Radian/Function/Connected/Sequential/GridOff/Rect
     * – mode.brightness = 0     → the default brightness
     * – matrix_data = 0        → all matrix elements zero
     * – equations/param_x/y = "" (null-terminated by memset)
     * – stat_list_len = 0      → stat data cleared */

    Persist_ApplyBlock(&block);
    Persist_Save(&block);
}
