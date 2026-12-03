/**
 * @file    core_ui_test_globals.c
 * @brief   Definitions the calculator core expects from modules that are not
 *          compiled on the host (LVGL screens, fonts, RTOS handles, FLASH
 *          storage). Linked into every test that builds the core UI sources.
 */
#include "prgm_exec.h"
#include "calculator_core_test_stubs.h"

/* LVGL screen pointers: no UI is created on the host */
lv_obj_t *ui_matrix_screen             = NULL;
lv_obj_t *ui_matrix_edit_screen        = NULL;
lv_obj_t *ui_graph_yeq_screen          = NULL;
lv_obj_t *ui_param_yeq_screen          = NULL;
lv_obj_t *ui_graph_range_screen        = NULL;
lv_obj_t *ui_graph_zoom_factors_screen = NULL;
lv_obj_t *ui_stat_edit_screen          = NULL;
lv_obj_t *ui_stat_results_screen       = NULL;

const lv_font_t jetbrains_mono_24 = {0};
const lv_font_t jetbrains_mono_20 = {0};

SemaphoreHandle_t xLVGL_Mutex       = NULL;
SemaphoreHandle_t xLVGL_Ready       = NULL;
osMessageQId      keypadQueueHandle = NULL;

/* Program store and editor buffers (owned by prgm_exec.c / ui_prgm.c on target) */
ProgramStore_t g_prgm_store;
char    prgm_edit_lines[PRGM_MAX_LINES][PRGM_MAX_LINE_LEN];
uint8_t prgm_edit_num_lines = 0;

/* Backing store for the CalcHistory_* stubs in prgm_exec_test_stubs.h */
HistoryEntry_t history[HISTORY_LINE_COUNT];
uint8_t        history_count         = 0;
int8_t         history_recall_offset = 0;

/* FLASH storage and power: nothing to do on the host */
bool Persist_Save(PersistBlock_t *b)             { (void)b; return true; }
const PersistBlock_t *Persist_Load(void)         { return NULL; }
void Persist_BuildBlock(PersistBlock_t *b)       { memset(b, 0, sizeof(*b)); }
void Persist_ApplyBlock(const PersistBlock_t *b) { (void)b; }
bool Prgm_Save(void)                             { return false; }
void Prgm_Init(void)                             {}
bool Prgm_Load(void)                             { return false; }
void Power_DisplayBlankAndMessage(void)          {}
