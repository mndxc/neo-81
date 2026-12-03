/**
 * @file    prgm_test_globals.c
 * @brief   The calculator state prgm_exec.c reads on the host, declared in
 *          prgm_exec_test_stubs.h; shared by test_prgm_exec and fuzz_prgm.
 */

#include "prgm_exec.h"
#include "prgm_exec_test_stubs.h"

CalcMode_t     current_mode          = MODE_NORMAL;
double         ans                   = 0.0;
bool           ans_is_matrix         = false;
bool           angle_degrees         = false;

HistoryEntry_t history[HISTORY_LINE_COUNT];
uint8_t        history_count         = 0;
int8_t         history_recall_offset = 0;

ExprBuffer_t   expr;

char           prgm_edit_lines[PRGM_MAX_LINES][PRGM_MAX_LINE_LEN];
uint8_t        prgm_edit_num_lines   = 0;

ProgramStore_t g_prgm_store;
