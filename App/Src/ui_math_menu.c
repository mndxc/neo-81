/**
 * @file    ui_math_menu.c
 * @brief   MATH (MATH/NUM/HYP/PRB) and TEST menu UI.
 *
 * Part of the calculator UI super-module.
 */

#include "ui_math_menu.h"
#include "ui_menu_screen.h"
#include "calc_engine.h"   /* CALC_SYM_* */
#include <stdio.h>
#include "ui_shared.h"
#include "calculator_core.h"
#include "ui_input.h"
#include "expr_editor.h"
#include "ui_prgm.h"
#include "prgm_editor.h"
#include "graph_ui.h"
#include "ui_palette.h"

/*---------------------------------------------------------------------------
 * Constants
 *---------------------------------------------------------------------------*/

#define MATH_TAB_COUNT  4   /* MATH NUM HYP PRB */
#define TEST_ITEM_COUNT 6   /* = ≠ > ≥ < ≤    */

/*---------------------------------------------------------------------------
 * Private types
 *---------------------------------------------------------------------------*/

typedef struct {
    const char *display;
    const char *insert;
} MenuItem_t;

/*---------------------------------------------------------------------------
 * Private data — MATH/NUM/HYP/PRB
 *---------------------------------------------------------------------------*/

static const char *const math_tab_names[MATH_TAB_COUNT]      = {"MATH", "NUM", "HYP", "PRB"};
static const uint8_t     math_tab_item_count[MATH_TAB_COUNT] = {8, 4, 6, 3};
static const int         math_tab_x[MATH_TAB_COUNT]          = {4, 80, 140, 205};

/* Merged display+insert data for each MATH menu item */
static const MenuItem_t math_menu_items[MATH_TAB_COUNT][8] = {
    {
        /* MATH tab */
        {CALC_SYM_R_TO_P "(", CALC_SYM_R_TO_P "("},
        {CALC_SYM_P_TO_R "(", CALC_SYM_P_TO_R "("},
        {CALC_SYM_CUBE, CALC_SYM_CUBE},
        {"\xC2\xB3\xE2\x88\x9A(", CALC_SYM_CBRT "("},   /* ³√( cube root */
        {"!", "!"},
        {"\xC2\xB0", "\xC2\xB0"},   /* ° */
        {"r", "r"},
        {"NDeriv(", "NDeriv("},   /* NDeriv(expr,ΔX) at the current X (p. 2-4) */
    },
    {
        /* NUM tab */
        {"Round(", "Round("},   /* takes an argument list: Round(x,digits) */
        {"IPart", "IPart "},   /* prefix functions: no '(' (guidebook p. 2-6) */
        {"FPart", "FPart "},
        {"Int", "Int "},       /* as the example and notes spell it; the menu list says int */
        {NULL, NULL},
        {NULL, NULL},
        {NULL, NULL},
        {NULL, NULL},
    },
    {
        /* HYP tab */
        {"sinh", "sinh "},    /* prefix functions: no '(' (guidebook p. 2-7) */
        {"cosh", "cosh "},
        {"tanh", "tanh "},
        {"sinh" CALC_SYM_INV, "sinh" CALC_SYM_INV " "},   /* sinh⁻¹ */
        {"cosh" CALC_SYM_INV, "cosh" CALC_SYM_INV " "},
        {"tanh" CALC_SYM_INV, "tanh" CALC_SYM_INV " "},
        {NULL, NULL},
        {NULL, NULL},
    },
    {
        /* PRB tab */
        {"Rand", "Rand"},
        {"nPr", " nPr "},
        {"nCr", " nCr "},
        {NULL, NULL},
        {NULL, NULL},
        {NULL, NULL},
        {NULL, NULL},
        {NULL, NULL},
    },
};

/*---------------------------------------------------------------------------
 * Private data — TEST
 *---------------------------------------------------------------------------*/

static const MenuItem_t test_menu_items[TEST_ITEM_COUNT] = {
    {"=", "="},
    {"\xE2\x89\xA0", "\xE2\x89\xA0"},   /* U+2260 ≠ */
    {">", ">"},
    {"\xE2\x89\xA5", "\xE2\x89\xA5"},   /* U+2265 ≥ */
    {"<", "<"},
    {"\xE2\x89\xA4", "\xE2\x89\xA4"},   /* U+2264 ≤ */
};

/* Pre-formatted "N:symbol" display labels for MenuTabDesc_t. */
static const char *const test_display_labels[TEST_ITEM_COUNT] = {
    "1:=",
    "2:\xE2\x89\xA0",   /* 2:≠ */
    "3:>",
    "4:\xE2\x89\xA5",   /* 4:≥ */
    "5:<",
    "6:\xE2\x89\xA4",   /* 6:≤ */
};


/*---------------------------------------------------------------------------
 * Module state
 *---------------------------------------------------------------------------*/

static MenuScreen_t s_math_ms;
static MenuScreen_t s_test_ms;

/*---------------------------------------------------------------------------
 * Screen show/hide
 *---------------------------------------------------------------------------*/

void Math_ShowScreen(void) { lv_obj_clear_flag(s_math_ms.screen, LV_OBJ_FLAG_HIDDEN); }
void Math_HideScreen(void) { lv_obj_add_flag(s_math_ms.screen, LV_OBJ_FLAG_HIDDEN); }
void Test_ShowScreen(void) { lv_obj_clear_flag(s_test_ms.screen, LV_OBJ_FLAG_HIDDEN); }
void Test_HideScreen(void) { lv_obj_add_flag(s_test_ms.screen, LV_OBJ_FLAG_HIDDEN); }

/*---------------------------------------------------------------------------
 * MATH insert helper (preserves PRGM_EDITOR / Y= / normal routing)
 *---------------------------------------------------------------------------*/

static void math_menu_insert(const char *ins)
{
    Platform_LvglLock();
    lv_obj_add_flag(s_math_ms.screen, LV_OBJ_FLAG_HIDDEN);
    Platform_LvglUnlock();

    if (s_math_ms.nav.return_mode == MODE_PRGM_EDITOR) {
        PrgmEditor_MenuInsert(ins);
    } else if (s_math_ms.nav.return_mode == MODE_GRAPH_YEQ) {
        Calc_SetMode(MODE_GRAPH_YEQ);
        Yeq_Insert(ins);
    } else {
        Calc_SetMode(MODE_NORMAL);
        ExprEditor_Insert(ins);
        Ui_UpdateCalculatorDisplay();
    }
    s_math_ms.nav.return_mode = MODE_NORMAL;
}

/*---------------------------------------------------------------------------
 * MATH MenuScreen_t descriptor and callbacks
 *---------------------------------------------------------------------------*/

static void math_tab0_get_label(int idx, char *buf, size_t len) { snprintf(buf, len, "%d:%s", idx + 1, math_menu_items[0][idx].display); }
static void math_tab1_get_label(int idx, char *buf, size_t len) { snprintf(buf, len, "%d:%s", idx + 1, math_menu_items[1][idx].display); }
static void math_tab2_get_label(int idx, char *buf, size_t len) { snprintf(buf, len, "%d:%s", idx + 1, math_menu_items[2][idx].display); }
static void math_tab3_get_label(int idx, char *buf, size_t len) { snprintf(buf, len, "%d:%s", idx + 1, math_menu_items[3][idx].display); }

static void math_on_select(int idx, lv_obj_t *screen)
{
    (void)screen;
    int tab = (int)s_math_ms.active_tab;
    if (tab < MATH_TAB_COUNT && idx >= 0 && idx < (int)math_tab_item_count[tab]) {
        const char *ins = math_menu_items[tab][idx].insert;
        if (ins) math_menu_insert(ins);
    }
}

static void math_on_cancel(lv_obj_t *screen)
{
    (void)screen;
    Ui_MenuClose(TOKEN_MATH);
    Ui_UpdateCalculatorDisplay();
}

/* TOKEN_MATH closes without reopening (return true); graph-nav and other
 * menu-opening keys fall through to Input_HandleKey via DefaultExtra. */
static bool math_on_extra(Token_t t, MenuScreen_t *ms)
{
    if (t == TOKEN_MATH) {
        math_on_cancel(NULL);
        return true;
    }
    return MenuScreen_DefaultExtra(t, ms);
}

static const MenuTabDesc_t s_math_tabs[MATH_TAB_COUNT] = {
    {8, NULL, math_tab0_get_label, math_on_select},
    {4, NULL, math_tab1_get_label, math_on_select},
    {6, NULL, math_tab2_get_label, math_on_select},
    {3, NULL, math_tab3_get_label, math_on_select},
};

static const MenuScreenDesc_t s_math_desc = {
    .tab_count     = MATH_TAB_COUNT,
    .tab_names     = math_tab_names,
    .tab_x         = math_tab_x,
    .default_tab   = 0,
    .title         = NULL,
    .tabs          = s_math_tabs,
    .left_mode     = 0,
    .right_mode    = 0,
    .on_cancel     = math_on_cancel,
    .on_tab_switch = NULL,
    .on_extra      = math_on_extra,
};

/*---------------------------------------------------------------------------
 * TEST MenuScreen_t descriptor and callbacks
 *---------------------------------------------------------------------------*/

static void test_on_select(int idx, lv_obj_t *screen)
{
    (void)screen;
    if (idx < 0 || idx >= TEST_ITEM_COUNT) return;
    const char *ins = test_menu_items[idx].insert;
    if (!ins) return;

    Platform_LvglLock();
    lv_obj_add_flag(s_test_ms.screen, LV_OBJ_FLAG_HIDDEN);
    Platform_LvglUnlock();

    if (s_test_ms.nav.return_mode == MODE_PRGM_EDITOR) {
        PrgmEditor_MenuInsert(ins);
    } else if (s_test_ms.nav.return_mode == MODE_GRAPH_YEQ) {
        Calc_SetMode(MODE_GRAPH_YEQ);
        Yeq_Insert(ins);
    } else {
        Calc_SetMode(MODE_NORMAL);
        ExprEditor_Insert(ins);
        Ui_UpdateCalculatorDisplay();
    }
    s_test_ms.nav.return_mode = MODE_NORMAL;
}

static void test_on_cancel(lv_obj_t *screen)
{
    (void)screen;
    Ui_MenuClose(TOKEN_TEST);
}

static const MenuTabDesc_t s_test_tab = {
    TEST_ITEM_COUNT, test_display_labels, NULL, test_on_select};

static const MenuScreenDesc_t s_test_desc = {
    .tab_count     = 0,
    .tab_names     = NULL,
    .tab_x         = NULL,
    .default_tab   = 0,
    .title         = "TEST",
    .tabs          = &s_test_tab,
    .left_mode     = 0,
    .right_mode    = 0,
    .on_cancel     = test_on_cancel,
    .on_tab_switch = NULL,
    .on_extra      = MenuScreen_DefaultExtra,
};

/*---------------------------------------------------------------------------
 * Screen initialisation
 *---------------------------------------------------------------------------*/

void Math_Init(void)
{
    MenuScreen_Init(&s_math_ms, &s_math_desc, lv_scr_act());
}

void Test_Init(void)
{
    MenuScreen_Init(&s_test_ms, &s_test_desc, lv_scr_act());
}

/*---------------------------------------------------------------------------
 * Display update
 *---------------------------------------------------------------------------*/

void Math_UpdateDisplay(void)
{
    MenuScreen_UpdateDisplay(&s_math_ms);
}

/*---------------------------------------------------------------------------
 * Token handlers
 *---------------------------------------------------------------------------*/

bool Math_HandleKey(Token_t t) { return MenuScreen_HandleToken(&s_math_ms, t); }
bool Test_HandleKey(Token_t t) { return MenuScreen_HandleToken(&s_test_ms, t); }

/*---------------------------------------------------------------------------
 * Open / close helpers (called from Ui_MenuOpen / Ui_MenuClose in calculator_core.c)
 *---------------------------------------------------------------------------*/

void Math_MenuOpen(CalcMode_t return_to)
{
    s_math_ms.nav.return_mode = return_to;
    Calc_SetMode(MODE_MATH_MENU);
    Platform_LvglLock();
    lv_obj_clear_flag(s_math_ms.screen, LV_OBJ_FLAG_HIDDEN);
    MenuScreen_ResetAndShow(&s_math_ms);
    Platform_LvglUnlock();
}

void Test_MenuOpen(CalcMode_t return_to)
{
    s_test_ms.nav.return_mode = return_to;
    Calc_SetMode(MODE_TEST_MENU);
    Platform_LvglLock();
    lv_obj_clear_flag(s_test_ms.screen, LV_OBJ_FLAG_HIDDEN);
    MenuScreen_ResetAndShow(&s_test_ms);
    Platform_LvglUnlock();
}

CalcMode_t Math_MenuClose(void)
{
    CalcMode_t ret            = s_math_ms.nav.return_mode;
    s_math_ms.nav.return_mode = MODE_NORMAL;
    return ret;
}

CalcMode_t Test_MenuClose(void)
{
    CalcMode_t ret            = s_test_ms.nav.return_mode;
    s_test_ms.nav.return_mode = MODE_NORMAL;
    return ret;
}
