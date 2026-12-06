/**
 * @file    ui_stat.c
 * @brief   STAT menu, DATA list editor, and results screen UI.
 *
 * Three modes:
 *   MODE_STAT_MENU    — three-tab menu (CALC / DRAW / DATA)
 *   MODE_STAT_EDIT    — two-column list editor for (x,y) data pairs
 *   MODE_STAT_RESULTS — multi-line readout of last statistical computation
 *
 * Every menu item but Edit copies its instruction to the cursor (p. 7-2);
 * Stat_TryExecute runs it on ENTER, from the Home screen or a program.
 */

#include "ui_stat.h"
#include "mode_dispatcher.h"
#include "ui_error.h"
#include "ui_menu_screen.h"
#include "ui_shared.h"
#include "calc_engine.h"
#include "calculator_core.h"
#include "calc_stat.h"
#include "graph.h"
#include "ui_palette.h"
#include "calc_state.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/*
 * Owns:     s_stat_ms (MenuScreen_t for STAT), stat display labels, and key
 *           dispatch for MODE_STAT.
 * Not owns: stat_data[] and stat_results (owned by calc_stat.c).
 * Locks:    All label-update calls require Platform_LvglLock() from the caller.
 */

/*---------------------------------------------------------------------------
 * Constants
 *---------------------------------------------------------------------------*/

#define STAT_TAB_COUNT 3   /* CALC, DRAW, DATA */

static const char *const stat_tab_names[STAT_TAB_COUNT] = {"CALC", "DRAW", "DATA"};

static const char *const stat_calc_names[5] = {
    "1:1-Var", "2:LinReg", "3:LnReg", "4:ExpReg", "5:PwrReg"};
static const char *const stat_draw_names[3] = {
    "1:Hist", "2:Scatter", "3:xyLine"};
static const char *const stat_data_names[4] = {
    "1:Edit", "2:ClrStat", "3:xSort", "4:ySort"};

/*---------------------------------------------------------------------------
 * Module state
 *---------------------------------------------------------------------------*/

/* ui_stat_results_screen is public (referenced externally via Stat_HideResultsScreen) */
lv_obj_t *ui_stat_results_screen = NULL;

/* MenuScreen_t for the 3-tab STAT menu */
static MenuScreen_t s_stat_ms;

/* Module-private stat data and results — accessed via Stat_GetData/GetResults/SetData */
static StatData_t    stat_data    = {{0}, {0}, 0};
static StatResults_t stat_results = {0};

const StatData_t    *Stat_GetData(void) { return &stat_data; }
const StatResults_t *Stat_GetResults(void) { return &stat_results; }
void                 Stat_SetData(const StatData_t *src) { memcpy(&stat_data, src, sizeof(stat_data)); }
void                 Stat_WriteListX(uint8_t index, double value)
{
    if (index >= 1 && index <= stat_data.list_len) stat_data.list_x[index - 1] = value;
}
void Stat_WriteListY(uint8_t index, double value)
{
    if (index >= 1 && index <= stat_data.list_len) stat_data.list_y[index - 1] = value;
}

/* LVGL objects — results screen */
static lv_obj_t *stat_results_lbl = NULL;

/*---------------------------------------------------------------------------
 * Internal helpers
 *---------------------------------------------------------------------------*/

/** Format a stat value for display in the DATA editor (up to 10 chars). */
static void stat_fmt(double v, char *buf, size_t len)
{
    Calc_FormatResult(CalcState_Get(), v, buf, (uint8_t)(len < 255 ? len : 255));
}

/* Show the results of the last calculation (p. 7-7, 7-8). From the Home
 * screen the results screen takes the keys; a running program goes on. */
static void stat_show_results(void)
{
    Platform_LvglLock();
    Ui_HideAllScreens();
    lv_obj_clear_flag(ui_stat_results_screen, LV_OBJ_FLAG_HIDDEN);
    Stat_UpdateResultsDisplay();
    Platform_LvglUnlock();
    if (Calc_GetMode() != MODE_PRGM_RUNNING) Calc_SetMode(MODE_STAT_RESULTS);
}

/* CALC: the instruction's statistics. A regression calculates the standard
 * results too (p. 7-8); a model the data can't fit is not valid. */
static void stat_run_calc(uint8_t item)
{
    CalcStat_Compute1Var(&stat_data, &stat_results);
    bool ok = stat_results.valid;
    switch (item) {
    case 1: ok = ok && CalcStat_ComputeLinReg(&stat_data, &stat_results); break;
    case 2: ok = ok && CalcStat_ComputeLnReg(&stat_data, &stat_results); break;
    case 3: ok = ok && CalcStat_ComputeExpReg(&stat_data, &stat_results); break;
    case 4: ok = ok && CalcStat_ComputePwrReg(&stat_data, &stat_results); break;
    default: break;
    }
    stat_results.valid = ok;
    stat_show_results();
}

/* DRAW: plotted on the graph of the selected functions, as a drawing (p. 7-14). */
static CalcError_t stat_run_draw(uint8_t item)
{
    CalcError_t err = CALC_OK;
    Platform_LvglLock();
    Ui_HideAllScreens();
    switch (item) {
    case 0: err = Graph_DrawHistogram(&stat_data); break;
    case 1: Graph_DrawScatter(&stat_data); break;
    case 2: Graph_DrawXYLine(&stat_data); break;
    }
    Platform_LvglUnlock();
    return err;
}

/* An item's instruction: its name without the "n:" (p. 7-2). */
static const char *instr(const char *item) { return item + 2; }

static bool is_instr(const char *line, const char *item) { return strcmp(line, instr(item)) == 0; }

bool Stat_TryExecute(const char *line, CalcError_t *err)
{
    *err = CALC_OK;
    for (uint8_t i = 0; i < 5; i++)
        if (is_instr(line, stat_calc_names[i])) {
            stat_run_calc(i);
            return true;
        }
    for (uint8_t i = 0; i < 3; i++)
        if (is_instr(line, stat_draw_names[i])) {
            *err = stat_run_draw(i);
            return true;
        }
    if (is_instr(line, stat_data_names[1])) {
        CalcStat_Clear(&stat_data);
        memset(&stat_results, 0, sizeof stat_results);   /* the results variables too (p. 7-3) */
    } else if (is_instr(line, stat_data_names[2])) {
        CalcStat_SortX(&stat_data);
    } else if (is_instr(line, stat_data_names[3])) {
        CalcStat_SortY(&stat_data);
    } else {
        return false;
    }
    return true;
}

/*---------------------------------------------------------------------------
 * MenuScreen_t descriptor and callbacks
 *---------------------------------------------------------------------------*/

/* Every item but Edit copies its instruction to the cursor (p. 7-2). */
static void stat_insert(const char *item)
{
    Platform_LvglLock();
    Stat_HideMenuScreen();
    Platform_LvglUnlock();
    Ui_MenuInsertText(instr(item), &s_stat_ms.nav.return_mode);
}

static void stat_calc_on_select(int idx, lv_obj_t *screen)
{
    (void)screen;
    stat_insert(stat_calc_names[idx]);
}

static void stat_draw_on_select(int idx, lv_obj_t *screen)
{
    (void)screen;
    stat_insert(stat_draw_names[idx]);
}

static void stat_data_on_select(int idx, lv_obj_t *screen)
{
    (void)screen;
    if (idx == 0) Stat_EditOpen();
    else stat_insert(stat_data_names[idx]);
}

static void stat_on_cancel(lv_obj_t *screen)
{
    (void)screen;
    Ui_MenuClose(TOKEN_STAT);
    Ui_UpdateCalculatorDisplay();
}

static const int s_tab_x[STAT_TAB_COUNT] = {4, 90, 190};

static const MenuTabDesc_t s_tabs[STAT_TAB_COUNT] = {
    {5, stat_calc_names, NULL, stat_calc_on_select},
    {3, stat_draw_names, NULL, stat_draw_on_select},
    {4, stat_data_names, NULL, stat_data_on_select},
};

static const MenuScreenDesc_t s_desc = {
    .tab_count     = STAT_TAB_COUNT,
    .tab_names     = stat_tab_names,
    .tab_x         = s_tab_x,
    .default_tab   = 0,
    .title         = NULL,
    .tabs          = s_tabs,
    .left_mode     = 0,
    .right_mode    = 0,
    .on_cancel     = stat_on_cancel,
    .on_tab_switch = NULL,
    .on_extra      = NULL,
};

/*---------------------------------------------------------------------------
 * Screen show/hide
 *---------------------------------------------------------------------------*/

/* Caller must hold Platform_LvglLock(). */
void Stat_ShowMenuScreen(void) { lv_obj_clear_flag(s_stat_ms.screen, LV_OBJ_FLAG_HIDDEN); }
/* Caller must hold Platform_LvglLock(). */
void Stat_HideMenuScreen(void) { lv_obj_add_flag(s_stat_ms.screen, LV_OBJ_FLAG_HIDDEN); }
/* Caller must hold Platform_LvglLock(). */
void Stat_ShowResultsScreen(void) { lv_obj_clear_flag(ui_stat_results_screen, LV_OBJ_FLAG_HIDDEN); }
/* Caller must hold Platform_LvglLock(). */
void Stat_HideResultsScreen(void) { lv_obj_add_flag(ui_stat_results_screen, LV_OBJ_FLAG_HIDDEN); }

/*---------------------------------------------------------------------------
 * UI Initialization
 *---------------------------------------------------------------------------*/

void Stat_Init(void)
{
    MenuScreen_Init(&s_stat_ms, &s_desc, lv_scr_act());
}

void Stat_InitResults(void)
{
    lv_obj_t *scr          = lv_scr_act();
    ui_stat_results_screen = Ui_CreateScreen(scr);

    stat_results_lbl = lv_label_create(ui_stat_results_screen);
    lv_obj_set_pos(stat_results_lbl, 4, 4);
    lv_obj_set_style_text_font(stat_results_lbl, &jetbrains_mono_24, 0);
    lv_obj_set_style_text_color(stat_results_lbl,
                                lv_color_hex(COLOR_WHITE), 0);
    lv_label_set_text(stat_results_lbl, "");
}

/*---------------------------------------------------------------------------
 * Display Updates
 *---------------------------------------------------------------------------*/

/* Caller must hold Platform_LvglLock(). */
void Stat_UpdateDisplay(void)
{
    MenuScreen_UpdateDisplay(&s_stat_ms);
}

/* Caller must hold Platform_LvglLock(). */
void Stat_UpdateResultsDisplay(void)
{
    char buf[256];
    int  pos = 0;

    if (!stat_results.valid) {
        lv_label_set_text(stat_results_lbl, "ERR:no data");
        return;
    }

    /* 1-Var results are always present when valid */
    if (stat_results.n > 0.0) {
        char tmp[24];
        stat_fmt(stat_results.n, tmp, sizeof(tmp));
        pos += snprintf(buf + pos, sizeof(buf) - (size_t)pos, "n=%s\n", tmp);
        stat_fmt(stat_results.mean_x, tmp, sizeof(tmp));
        pos += snprintf(buf + pos, sizeof(buf) - (size_t)pos, "x\xCC\x84=%s\n", tmp);
        stat_fmt(stat_results.sx, tmp, sizeof(tmp));
        pos += snprintf(buf + pos, sizeof(buf) - (size_t)pos, "Sx=%s\n", tmp);
        stat_fmt(stat_results.sigma_x, tmp, sizeof(tmp));
        pos += snprintf(buf + pos, sizeof(buf) - (size_t)pos, "\xCF\x83x=%s\n", tmp);
        stat_fmt(stat_results.sum_x, tmp, sizeof(tmp));
        pos += snprintf(buf + pos, sizeof(buf) - (size_t)pos, "\xCE\xA3x=%s\n", tmp);
        stat_fmt(stat_results.sum_x2, tmp, sizeof(tmp));
        pos += snprintf(buf + pos, sizeof(buf) - (size_t)pos, "\xCE\xA3x\xC2\xB2=%s", tmp);
    }

    /* Regression results (reg_a non-zero = regression was run) */
    if (stat_results.reg_a != 0.0 || stat_results.reg_b != 0.0) {
        char tmp[24];
        stat_fmt(stat_results.reg_a, tmp, sizeof(tmp));
        pos += snprintf(buf + pos, sizeof(buf) - (size_t)pos, "\na=%s", tmp);
        stat_fmt(stat_results.reg_b, tmp, sizeof(tmp));
        pos += snprintf(buf + pos, sizeof(buf) - (size_t)pos, "\nb=%s", tmp);
        stat_fmt(stat_results.reg_r, tmp, sizeof(tmp));
        pos += snprintf(buf + pos, sizeof(buf) - (size_t)pos, "\nr=%s", tmp);
    }

    if (pos == 0) buf[0] = '\0';
    lv_label_set_text(stat_results_lbl, buf);
}

/*---------------------------------------------------------------------------
 * Token Handlers
 *---------------------------------------------------------------------------*/

bool Stat_HandleKey(Token_t t)
{
    return MenuScreen_HandleToken(&s_stat_ms, t);
}

bool Stat_HandleResultsKey(Token_t t)
{
    /* Any key returns to the Home screen the instruction ran from. */
    (void)t;
    Calc_SetMode(MODE_NORMAL);
    Platform_LvglLock();
    Stat_HideResultsScreen();
    Platform_LvglUnlock();
    Ui_UpdateCalculatorDisplay();
    return true;
}

/*---------------------------------------------------------------------------
 * Open / close helpers (called from Ui_MenuOpen / Ui_MenuClose in calculator_core.c)
 *---------------------------------------------------------------------------*/

/* Caller must hold Platform_LvglLock(). */
void Stat_MenuOpen(CalcMode_t return_to)
{
    s_stat_ms.nav.return_mode = return_to;
    Calc_SetMode(MODE_STAT_MENU);
    lv_obj_clear_flag(s_stat_ms.screen, LV_OBJ_FLAG_HIDDEN);
    MenuScreen_ResetAndShow(&s_stat_ms);
}

CalcMode_t Stat_MenuClose(void)
{
    CalcMode_t ret            = s_stat_ms.nav.return_mode;
    s_stat_ms.nav.return_mode = MODE_NORMAL;
    return ret;
}
