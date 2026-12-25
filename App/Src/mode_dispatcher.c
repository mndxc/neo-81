/**
 * @file  mode_dispatcher.c
 * @brief Token dispatch table and FreeRTOS calculator core task.
 *
 * Dispatch_Token() is the single entry point for all calculator token processing.
 * It walks a static routing table (k_route_table[]) and invokes the first
 * matching handler that returns true.
 *
 * Navigation helpers (Ui_HideAllScreens, Ui_MenuOpen/close, Ui_MenuInsertText)
 * live here because they are called only from mode handler modules
 * that already depend on this layer.
 */

#include "app_common.h"
#include "calc_engine.h"
#include "graph.h"
#include "graph_draw.h"
#include "persist.h"
#include "prgm_exec.h"
#include "ui_shared.h"
#include "calc_history.h"
#include "calculator_core.h"
#include "ui_mode.h"
#include "ui_input.h"
#include "ui_math_menu.h"
#include "ui_matrix.h"
#include "ui_prgm.h"
#include "prgm_editor.h"
#include "ui_prgm_ctl.h"
#include "ui_prgm_io.h"
#include "ui_prgm_exec.h"
#include "ui_prgm_mode.h"
#include "ui_stat.h"
#include "calc_stat.h"
#include "ui_draw.h"
#include "ui_vars.h"
#include "ui_yvars.h"
#include "ui_reset.h"
#include "ui_error.h"
#include "graph_ui.h"
#include "ui_param_yeq.h"
#include "graph_ui_range.h"
#include "ui_graph_zoom.h"
#include "ui_palette.h"
#include "expr_util.h"
#include "expr_editor.h"
#include "lvgl.h"
#include "calc_mode_topology.h"
#include "mode_dispatcher.h"
#include "ui_main_display.h"
#include "calc_state.h"
#include "platform.h"
#include <assert.h>
#include <inttypes.h>
#include <math.h>
#include "ui_busy.h"
#include "ui_battery.h"
#include "ui_brightness.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*---------------------------------------------------------------------------
 * External references
 *---------------------------------------------------------------------------*/

extern const uint32_t TI81_LookupTable_Size;


/*---------------------------------------------------------------------------
 * Navigation helpers
 *---------------------------------------------------------------------------*/

/* Hides every graph editor, menu overlay, and the graph canvas.
 * Must be called inside Platform_LvglLock(). */
void Ui_HideAllScreens(void)
{
    Graph_HideYeqScreen();
    ParamYeq_HideScreen();
    Graph_HideRangeScreen();
    Zoom_HideScreen();
    Graph_HideZoomFactorsScreen();
    Mode_HideScreen();
    Math_HideScreen();
    Test_HideScreen();
    Matrix_HideMenuScreen();
    Matrix_HideEditScreen();
    Stat_HideMenuScreen();
    Stat_HideEditScreen();
    Stat_HideResultsScreen();
    Draw_HideScreen();
    Vars_HideScreen();
    Yvars_HideScreen();
    Reset_HideScreen();
    Error_HideScreen();
    PrgmUi_HideScreens();
    Graph_SetVisible(false);
}

/* Opens a menu (MATH, TEST, or MATRIX) from any screen.
 * return_to: the mode to restore when the menu is closed.
 * Hides all screens first so no overlay leaks through. */
void Ui_MenuOpen(Token_t menu_token, CalcMode_t return_to)
{
    Platform_LvglLock();
    Ui_HideAllScreens();
    switch (menu_token) {
    case TOKEN_MATH:
        Math_MenuOpen(return_to);
        break;
    case TOKEN_TEST:
        Test_MenuOpen(return_to);
        break;
    case TOKEN_MATRX:
        Matrix_MenuOpen(return_to);
        break;
    case TOKEN_PRGM:
        PrgmUi_MenuOpen(return_to);
        break;
    case TOKEN_STAT:
        Stat_MenuOpen(return_to);
        break;
    case TOKEN_DRAW:
        Draw_MenuOpen(return_to);
        break;
    case TOKEN_VARS:
        Vars_MenuOpen(return_to);
        break;
    case TOKEN_Y_VARS:
        Yvars_MenuOpen(return_to);
        break;
    default:
        break;
    }
    Platform_LvglUnlock();
}

/* Closes a menu and restores the calling screen.
 * Returns the restored CalcMode_t (MODE_NORMAL, a Y= screen or the program editor).
 * Does NOT fall through; callers decide whether to return or break. */
CalcMode_t Ui_MenuClose(Token_t menu_token)
{
    CalcMode_t ret;
    switch (menu_token) {
    case TOKEN_MATH:
        ret = Math_MenuClose();
        break;
    case TOKEN_TEST:
        ret = Test_MenuClose();
        break;
    case TOKEN_MATRX:
        ret = Matrix_MenuClose();
        break;
    case TOKEN_PRGM:
        ret = PrgmUi_MenuClose();
        break;
    case TOKEN_STAT:
        ret = Stat_MenuClose();
        break;
    case TOKEN_DRAW:
        ret = Draw_MenuClose();
        break;
    case TOKEN_VARS:
        ret = Vars_MenuClose();
        break;
    case TOKEN_Y_VARS:
        ret = Yvars_MenuClose();
        break;
    default:
        ret = MODE_NORMAL;
        break;
    }
    Calc_SetMode(ret);
    Platform_LvglLock();
    Math_HideScreen();
    Test_HideScreen();
    Matrix_HideMenuScreen();
    Stat_HideMenuScreen();
    Stat_HideEditScreen();
    Stat_HideResultsScreen();
    Draw_HideScreen();
    Vars_HideScreen();
    Yvars_HideScreen();
    PrgmUi_HideScreens();
    if (ret == MODE_GRAPH_YEQ)
        Graph_ShowYeqScreen();
    else if (ret == MODE_GRAPH_PARAM_YEQ)
        ParamYeq_ShowScreen();
    Platform_LvglUnlock();
    return ret;
}

/**
 * @brief Generic cross-module helper that takes a menu item and inserts it
 *        into either the Y= editor or the normal calculator context, then
 *        returns context via pointers.
 */
void Ui_MenuInsertText(const char *ins, CalcMode_t *ret_mode)
{
    if (*ret_mode == MODE_PRGM_EDITOR) {
        PrgmEditor_MenuInsert(ins);
    } else if (*ret_mode == MODE_GRAPH_YEQ) {
        Yeq_Insert(ins);
    } else if (*ret_mode == MODE_GRAPH_PARAM_YEQ) {
        ParamYeq_Insert(ins);
    } else {
        Calc_SetMode(MODE_NORMAL);
        ExprEditor_Insert(ins);
        Ui_UpdateCalculatorDisplay();
    }
    *ret_mode = MODE_NORMAL;
}

/*---------------------------------------------------------------------------
 * Dispatch_Token dispatch infrastructure
 *---------------------------------------------------------------------------*/

typedef bool (*ModeHandler_fn)(Token_t);
typedef bool (*ModePredicate_fn)(Token_t);

/**
 * Registers one routing path in Dispatch_Token's dispatch table.
 * If pred is NULL, the entry fires when current_mode == mode.
 * If pred is non-NULL, pred(t) is called instead of the mode comparison.
 * The final table entry uses pred_always (always returns true) as the fallback.
 */
typedef struct {
    CalcMode_t       mode;    /* primary mode this entry handles */
    ModePredicate_fn pred;    /* if non-NULL, overrides mode comparison */
    ModeHandler_fn   handler;
} ModeRegistration_t;

#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))

/* Thin wrappers for handlers whose signatures differ from ModeHandler_fn. */
static bool dispatch_matrix_menu(Token_t t) { return Matrix_HandleKey(t); }
static bool dispatch_stat_menu(Token_t t) { return Stat_HandleKey(t); }

/*---------------------------------------------------------------------------
 * Route handlers
 *---------------------------------------------------------------------------*/

/* The state block and the programs, to the platform's storage. */
static void save_all(void)
{
    static PersistBlock_t block;   /* ~4 KB: static, not on the task stack */
    Persist_BuildBlock(&block);
    Persist_Save(&block);
    Prgm_Save();
}

void Dispatch_SaveAll(void)
{
    save_all();
}

void Dispatch_AutoPowerDown(void)
{
    if (Calc_GetMode() == MODE_PRGM_RUNNING) return;
    save_all();
    Platform_PowerOff();
}

static bool route_token_on(Token_t t)
{
    (void)t;
    if (Calc_GetMode() == MODE_PRGM_RUNNING) {   /* waiting at Pause/Input: ERROR 13 */
        Prgm_Break();
        return true;
    }
    bool power_down = (Calc_GetMode() == MODE_2ND);

    Platform_LvglLock();
    lv_obj_t *saving_lbl = lv_label_create(lv_scr_act());
    lv_label_set_text(saving_lbl, "Saving...");
    lv_obj_set_style_text_color(saving_lbl, lv_color_hex(COLOR_AMBER), 0);
    lv_obj_align(saving_lbl, LV_ALIGN_BOTTOM_MID, 0, -6);
    Platform_LvglUnlock();
    Platform_Delay(20);   /* let the render loop draw "Saving..." */

    save_all();

    Calc_SetMode(MODE_NORMAL);
    Calc_SetReturnMode(MODE_NORMAL);
    Prgm_ResetExecutionState();
    Platform_LvglLock();
    lv_obj_del(saving_lbl);
    Ui_HideAllScreens();
    Ui_UpdateStatusBar();
    Platform_LvglUnlock();

    if (power_down) {
        Platform_PowerOff();
    }
    return true;
}

static bool route_token_quit(Token_t t)
{
    (void)t;
    Calc_SetMode(MODE_NORMAL);
    Calc_SetReturnMode(MODE_NORMAL);
    Prgm_ResetExecutionState();
    Platform_LvglLock();
    Ui_HideAllScreens();
    Ui_UpdateStatusBar();
    Platform_LvglUnlock();
    return true;
}

static bool route_token_mode(Token_t t)
{
    (void)t;
    UiMode_Open();
    return true;
}

static bool route_token_reset(Token_t t)
{
    (void)t;
    Platform_LvglLock();
    Ui_HideAllScreens();
    Platform_LvglUnlock();
    Reset_MenuOpen(Calc_GetMode());
    return true;
}

/* MODE_PRGM_RUNNING always consumes the token regardless of handler return. */
static bool route_prgm_running(Token_t t)
{
    PrgmUi_HandleRunningKey(t);
    return true;
}

/* Normal-mode fallback: always fires last, always consumes the token. */
static bool route_normal_mode(Token_t t)
{
    Input_HandleKey(t);
    return true;
}

/*---------------------------------------------------------------------------
 * Route predicates
 *---------------------------------------------------------------------------*/

static bool pred_token_on(Token_t t) { return t == TOKEN_ON; }
static bool pred_token_quit(Token_t t) { return t == TOKEN_QUIT; }
static bool pred_prgm_editor(Token_t t);
/* MODE opens the MODE screen, except in the program editor, which has its
 * own MODE menus (p. 8-18). */
static bool pred_token_mode(Token_t t) { return t == TOKEN_MODE && !pred_prgm_editor(t); }
static bool pred_token_reset(Token_t t) { return t == TOKEN_RESET; }

static bool pred_prgm_new_name(Token_t t)
{
    (void)t;
    CalcMode_t cm = Calc_GetMode();
    CalcMode_t rm = Calc_GetReturnMode();
    return cm == MODE_PRGM_NEW_NAME ||
           (cm == MODE_ALPHA_LOCK && rm == MODE_PRGM_NEW_NAME);
}
static bool pred_prgm_editor(Token_t t)
{
    (void)t;
    CalcMode_t cm = Calc_GetMode();
    CalcMode_t rm = Calc_GetReturnMode();
    return cm == MODE_PRGM_EDITOR ||
           (cm == MODE_ALPHA_LOCK && rm == MODE_PRGM_EDITOR);
}

static bool pred_graph_mode(Token_t t)
{
    (void)t;
    CalcMode_t cm = Calc_GetMode();
    return cm == MODE_GRAPH_YEQ ||
           cm == MODE_GRAPH_RANGE ||
           cm == MODE_GRAPH_ZOOM ||
           cm == MODE_GRAPH_ZOOM_FACTORS ||
           cm == MODE_GRAPH_ZBOX ||
           cm == MODE_GRAPH_ZOOM_CURSOR ||
           cm == MODE_GRAPH_DRAW_CURSOR ||
           cm == MODE_GRAPH_TRACE ||
           cm == MODE_GRAPH_FREE_CURSOR ||
           cm == MODE_GRAPH_PARAM_YEQ;
}

static bool pred_always(Token_t t)
{
    (void)t;
    return true;
}

/*---------------------------------------------------------------------------
 * Unified routing table — every Dispatch_Token path in dispatch order.
 * If pred is NULL, the entry fires when current_mode == mode.
 * If pred is non-NULL, pred(t) determines whether the entry fires.
 * First matching entry whose handler returns true stops dispatch.
 * To add a new mode: insert one { .mode = MODE_XXX, .pred = NULL, .handler = yyy } row.
 *---------------------------------------------------------------------------*/
static const ModeRegistration_t k_route_table[] = {
    /* Global token overrides — highest priority regardless of mode ----------*/
    {MODE_NORMAL, pred_token_on, route_token_on},
    {MODE_NORMAL, pred_token_quit, route_token_quit},
    {MODE_NORMAL, pred_token_mode, route_token_mode},
    {MODE_NORMAL, pred_token_reset, route_token_reset},
    /* Program execution intercept (before per-mode table) ------------------*/
    {MODE_PRGM_RUNNING, NULL, route_prgm_running},
    /* Graph sub-modes — single entry; Graph_HandleKey in graph.c dispatches. */
    {MODE_NORMAL, pred_graph_mode, Graph_HandleKey},
    {MODE_MODE_SCREEN, NULL, UiMode_HandleKey},
    {MODE_MATH_MENU, NULL, Math_HandleKey},
    {MODE_TEST_MENU, NULL, Test_HandleKey},
    {MODE_MATRIX_MENU, NULL, dispatch_matrix_menu},
    {MODE_MATRIX_EDIT, NULL, Matrix_HandleEditKey},
    {MODE_STAT_MENU, NULL, dispatch_stat_menu},
    {MODE_STAT_EDIT, NULL, Stat_HandleEditKey},
    {MODE_STAT_RESULTS, NULL, Stat_HandleResultsKey},
    {MODE_DRAW_MENU, NULL, Draw_HandleKey},
    {MODE_VARS_MENU, NULL, Vars_HandleKey},
    {MODE_YVARS_MENU, NULL, Yvars_HandleKey},
    {MODE_PRGM_MENU, NULL, PrgmUi_HandleMenuKey},
    {MODE_PRGM_CTL_MENU, NULL, PrgmCtl_HandleKey},
    {MODE_PRGM_IO_MENU, NULL, PrgmIo_HandleKey},
    {MODE_PRGM_EXEC_MENU, NULL, PrgmExecMenu_HandleKey},
    {MODE_PRGM_MODE_NUMBER, NULL, PrgmMode_HandleNumberKey},
    {MODE_PRGM_MODE_GRAPH, NULL, PrgmMode_HandleGraphKey},
    {MODE_RESET_CONFIRM, NULL, Reset_HandleKey},
    {MODE_ERROR_SCREEN, NULL, Error_HandleKey},
    /* ALPHA_LOCK compound conditions (also fire when ALPHA_LOCK+return_mode) */
    {MODE_PRGM_NEW_NAME, pred_prgm_new_name, PrgmUi_HandleNameKey},
    {MODE_PRGM_EDITOR, pred_prgm_editor, PrgmUi_HandleEditorKey},
    /* STO intercept and normal-mode fallback --------------------------------*/
    {MODE_NORMAL, pred_always, route_normal_mode},
};

/**
 * @brief Processes a single calculator token from the keypad queue.
 * @param t  Token to execute.
 */
static void route_token(Token_t t)
{
    for (size_t i = 0; i < ARRAY_SIZE(k_route_table); i++) {
        const ModeRegistration_t *e     = &k_route_table[i];
        bool                      fires = e->pred ? e->pred(t) : (Calc_GetMode() == e->mode);
        if (fires && e->handler(t)) return;
    }
}

void Dispatch_Token(Token_t t)
{
    /* [2nd][UP]/[DOWN] work on every screen (guidebook p. 1-5); any other
     * key also hides the brightness level, then routes as usual. */
    if (Brightness_HandleKey(t)) return;
    /* An insert ends with INS again or a cursor-movement key (p. 1-13), in
     * every editor: before the key, so its screen draws the overwrite cursor. */
    if (t == TOKEN_LEFT || t == TOKEN_RIGHT || t == TOKEN_UP || t == TOKEN_DOWN) Calc_SetInsertMode(false);
    route_token(t);
    /* Any key that draws the graph (GRAPH, TRACE, ZOOM, DRAW, panning...) may
     * have hit an error that stops graphing (p. 1-26): shown here, once the
     * key's own screen changes are done. */
    Graph_ShowPlotError();
}

/*---------------------------------------------------------------------------
 * Keypad event handler
 *---------------------------------------------------------------------------*/

/**
 * @brief Translates a hardware key ID into a token and posts it to the queue.
 * @param key_id  Key ID (keypad.h), from the keypad driver or the simulator.
 */
/* The token the newest key press posted (TOKEN_NONE if it posted none: a
 * prefix key, or no function in this layer), for Dispatch_RepeatKey. */
static Token_t s_last_token = TOKEN_NONE;

void Dispatch_HardwareKey(uint8_t key_id)
{
    s_last_token = TOKEN_NONE;
    if (key_id == 0)
        return;

    if (key_id >= TI81_LookupTable_Size)
        return;

    KeyDefinition_t key           = TI81_LookupTable[key_id];
    Token_t         token_to_send = TOKEN_NONE;

    if (Calc_GetMode() == MODE_2ND) {
        token_to_send = key.second;
        Calc_SetMode(Calc_GetReturnMode());
        Calc_SetReturnMode(MODE_NORMAL);
        if (token_to_send == TOKEN_NONE) {
            Platform_LvglLock();
            Ui_UpdateStatusBar();
            Platform_LvglUnlock();
            return;
        }
    } else if (Calc_GetMode() == MODE_ALPHA) {
        token_to_send = key.alpha;
        Calc_SetMode(Calc_GetReturnMode());
        Calc_SetReturnMode(MODE_NORMAL);
        if (key.normal == TOKEN_ALPHA) {
            /* ALPHA again cancels alpha (p. 1-3), also the alpha STO turns
             * on: 0 STO ALPHA MATH stores to Rand (p. 2-8) */
            Platform_LvglLock();
            Ui_UpdateStatusBar();
            Platform_LvglUnlock();
            return;
        }
        if (token_to_send == TOKEN_NONE) {
            /* no letter on this key: its normal function (ENTER, DEL, CLEAR...) */
            token_to_send = key.normal;
            if (token_to_send == TOKEN_NONE) {
                Platform_LvglLock();
                Ui_UpdateStatusBar();
                Platform_LvglUnlock();
                return;
            }
        }
    } else if (Calc_GetMode() == MODE_ALPHA_LOCK) {
        if (key.normal == TOKEN_ALPHA) {
            Calc_SetMode(Calc_GetReturnMode());
            Calc_SetReturnMode(MODE_NORMAL);
            Platform_LvglLock();
            Ui_UpdateStatusBar();
            Platform_LvglUnlock();
            return;
        }
        /* Keys with no letter (ENTER, DEL, CLEAR, the arrows) keep their own
         * function: the guidebook names a program in alpha-lock and then
         * presses ENTER (p. 8-4). 2nd ends alpha-lock first, so that it has
         * one screen to return to (DEVIATIONS: 2nd in alpha-lock). */
        token_to_send = key.alpha;
        if (token_to_send == TOKEN_NONE) {
            token_to_send = key.normal;
            if (token_to_send == TOKEN_2ND) {
                Calc_SetMode(Calc_GetReturnMode());
                Calc_SetReturnMode(MODE_NORMAL);
            }
        }
    } else {
        token_to_send = key.normal;
    }

    if (token_to_send == TOKEN_2ND) {
        if (Calc_GetMode() == MODE_2ND) {
            Calc_SetMode(Calc_GetReturnMode());
            Calc_SetReturnMode(MODE_NORMAL);
        } else {
            Calc_SetReturnMode(Calc_GetMode());
            Calc_SetMode(MODE_2ND);
        }
        Platform_LvglLock();
        Ui_UpdateStatusBar();
        Platform_LvglUnlock();
        return;
    }
    if (token_to_send == TOKEN_ALPHA) {
        if (Calc_GetMode() == MODE_ALPHA) {
            Calc_SetMode(Calc_GetReturnMode());
            Calc_SetReturnMode(MODE_NORMAL);
        } else {
            Calc_SetReturnMode(Calc_GetMode());
            Calc_SetMode(MODE_ALPHA);
        }
        Platform_LvglLock();
        Ui_UpdateStatusBar();
        Platform_LvglUnlock();
        return;
    }
    if (token_to_send == TOKEN_A_LOCK) {
        Calc_SetReturnMode(Calc_GetMode());
        Calc_SetMode(MODE_ALPHA_LOCK);
        Platform_LvglLock();
        Ui_UpdateStatusBar();
        Platform_LvglUnlock();
        return;
    }

    if (token_to_send != TOKEN_NONE) {
        s_last_token = token_to_send;
        (void)Platform_PostToken(token_to_send);   /* a full queue drops the key */
    }
}

void Dispatch_RepeatKey(void)
{
    switch (s_last_token) {
    case TOKEN_UP:
    case TOKEN_DOWN:
    case TOKEN_LEFT:
    case TOKEN_RIGHT:
    case TOKEN_BRIGHT_UP:
    case TOKEN_BRIGHT_DOWN:
        (void)Platform_PostToken(s_last_token);
        break;
    default:
        break;
    }
}

void Calc_PressOn(void)
{
    if (Prgm_OnPressed()) (void)Platform_PostToken(TOKEN_ON);
}

/*---------------------------------------------------------------------------
 * Stat list accessors, for the engine's CalcContext_t (STAT data in expressions).
 *---------------------------------------------------------------------------*/
static double calc_stat_get_x(int n) { return Stat_GetData()->list_x[n - 1]; }
static double calc_stat_get_y(int n) { return Stat_GetData()->list_y[n - 1]; }
static int    calc_stat_get_len(void) { return Stat_GetData()->list_len; }

/* →{x}(n), →{y}(n): a point, or the one after the last, which adds a point
 * with X 0 and Y 1, as ClrStat leaves them (p. 7-16, 7-3). */
static bool calc_stat_set(bool y_list, int n, double value)
{
    const StatData_t *d = Stat_GetData();
    if (n < 1 || n > d->list_len + 1 || n > STAT_MAX_POINTS) return false;
    if (n == d->list_len + 1) {
        StatData_t grown    = *d;
        grown.list_x[n - 1] = 0.0;
        grown.list_y[n - 1] = 1.0;
        grown.list_len      = (uint8_t)n;
        Stat_SetData(&grown);
    }
    if (y_list) Stat_WriteListY((uint8_t)n, value);
    else Stat_WriteListX((uint8_t)n, value);
    return true;
}

static bool calc_stat_var(CalcStatVar_t v, double *out) { return CalcStat_Var(Stat_GetResults(), v, out); }

/* The RANGE variables in VARS RNG order (p. 3-17). */
static void range_values(double r[CALC_SYS_VAR_COUNT - CALC_RNG_XMIN])
{
    const GraphState_t *gs  = Graph_GetState();
    const double        v[] = {gs->x_min, gs->x_max, gs->x_scl, gs->y_min, gs->y_max,
                               gs->y_scl, gs->x_res, gs->t_min, gs->t_max, gs->t_step};
    memcpy(r, v, sizeof v);
}

/* Dim{x} and the RANGE variables, read by a line when it runs. */
static bool calc_sys_get(CalcSysVar_t v, double *out)
{
    double r[CALC_SYS_VAR_COUNT - CALC_RNG_XMIN];
    if (v == CALC_DIM_X) {
        *out = Stat_GetData()->list_len;
        return true;
    }
    if (v < CALC_RNG_XMIN || v >= CALC_SYS_VAR_COUNT) return false;
    range_values(r);
    *out = r[v - CALC_RNG_XMIN];
    return true;
}

/* →Dim{x} sets the list's length: shorter drops the points past it, longer
 * adds points X 0, Y 1 as ClrStat leaves them (p. 7-3). →Xres takes a whole
 * number 1 to 8 (p. 3-7, B-6); the other RANGE variables any value, as the
 * RANGE screen does, checked when the graph is drawn (ERROR 11). */
static CalcError_t calc_sys_set(CalcSysVar_t v, double value)
{
    if (v == CALC_DIM_X) {
        if (value != floor(value) || value < 0.0 || value > STAT_MAX_POINTS) return CALC_ERR_INVALID;
        StatData_t d = *Stat_GetData();
        for (int i = d.list_len; i < (int)value; i++) {
            d.list_x[i] = 0.0;
            d.list_y[i] = 1.0;
        }
        d.list_len = (uint8_t)value;
        Stat_SetData(&d);
        return CALC_OK;
    }
    if (v < CALC_RNG_XMIN || v >= CALC_SYS_VAR_COUNT) return CALC_ERR_SYNTAX;
    if (v == CALC_RNG_XRES && (value != floor(value) || value < 1.0 || value > 8.0))
        return CALC_ERR_INVALID;
    double r[CALC_SYS_VAR_COUNT - CALC_RNG_XMIN];
    range_values(r);
    r[v - CALC_RNG_XMIN] = value;
    Graph_SetWindow(r[0], r[1], r[3], r[4], r[2], r[5], r[6]);
    Graph_SetParamWindow(r[7], r[8], r[9]);
    return CALC_OK;
}

/*---------------------------------------------------------------------------
 * Start-up
 *---------------------------------------------------------------------------*/

void App_UiInit(void)
{
    Platform_LvglLock();
    UiMainDisplay_Init();
    GraphUi_Init();
    UiMode_Init();
    Math_Init();
    Test_Init();
    Matrix_Init();
    Stat_Init();
    Stat_InitEdit();
    Stat_InitResults();
    Draw_Init();
    Vars_Init();
    Yvars_Init();
    Reset_Init();
    Error_Init();
    Brightness_Init();
    Busy_Init();
    Battery_Init();
    PrgmUi_Init();
    Zoom_UpdateDisplay();
    UiMode_UpdateDisplay();
    Math_UpdateDisplay();
    Matrix_UpdateDisplay();
    Matrix_UpdateEditDisplay();
    Stat_UpdateDisplay();
    Vars_UpdateDisplay();
    Yvars_UpdateDisplay();
    CalcContext_t *ctx = CalcState_Get();
    ctx->y_equations   = Graph_GetState()->equations;
    ctx->y_count       = GRAPH_NUM_EQ;
    ctx->param_x       = Graph_GetState()->param_x;
    ctx->param_y       = Graph_GetState()->param_y;
    ctx->param_count   = GRAPH_NUM_PARAM;
    ctx->stat_x        = calc_stat_get_x;
    ctx->stat_y        = calc_stat_get_y;
    ctx->stat_len      = calc_stat_get_len;
    ctx->stat_set      = calc_stat_set;
    ctx->stat_var      = calc_stat_var;
    ctx->sys_get       = calc_sys_get;
    ctx->sys_set       = calc_sys_set;
    Prgm_Init();

    UiDisplay_Refresh();

    Brightness_Set(BRIGHTNESS_DEFAULT); /* replaced by the saved level, if any */
    {
        const PersistBlock_t *saved = Persist_Load();
        if (saved != NULL) {
            Persist_ApplyBlock(saved);
            UiDisplay_Refresh();
            Yeq_SyncLabels();
            UiMode_UpdateDisplay();
            Range_UpdateDisplay();
            ZoomFactors_UpdateDisplay();
        }
    }

    Platform_LvglUnlock();
}

/*---------------------------------------------------------------------------
 * Routing topology validator
 *---------------------------------------------------------------------------*/

/**
 * @brief Validate that every CalcMode_t value is covered by the routing table.
 *
 * Each mode in [0, MODE_COUNT) must appear in exactly one of:
 *   (a) k_route_table[] — a non-fallback pred fires when current_mode == mode
 *       (uses TOKEN_ENTER as a neutral token; return_mode at
 *        their default values so only mode-based predicates can fire), or
 *   (b) known_special_cases[] — modes intentionally handled by the fallback.
 *
 * The last table entry (pred_always → route_normal_mode) is the fallback and is
 * excluded from the "dedicated entry" check.
 *
 * Adding a 32nd mode without updating either the table or known_special_cases
 * causes this function to return false and print a diagnostic.
 */
bool ModeTopology_Validate(void)
{
    static const CalcMode_t known_special_cases[] = {
        MODE_NORMAL,      /* base mode: no dedicated entry; falls to Input_HandleKey */
        MODE_2ND,         /* overlay: no dedicated entry; falls to Input_HandleKey */
        MODE_ALPHA,       /* overlay: no dedicated entry; falls to Input_HandleKey */
        MODE_ALPHA_LOCK,  /* compound preds (pred_prgm_new_name/pred_prgm_editor) cover
                           * the ALPHA_LOCK+return_mode sub-cases; base case falls through */
    };
    static const size_t n_special =
        sizeof(known_special_cases) / sizeof(known_special_cases[0]);

    const Token_t neutral = TOKEN_ENTER;

    CalcMode_t saved_mode = Calc_GetMode();
    CalcMode_t saved_ret  = Calc_GetReturnMode();
    Calc_SetReturnMode(MODE_NORMAL);

    bool ok = true;

    for (int m = 0; m < MODE_COUNT; m++) {
        CalcMode_t mode = (CalcMode_t)m;

        bool has_dedicated = false;
        Calc_SetMode(mode);
        for (size_t i = 0; i < ARRAY_SIZE(k_route_table) - 1; i++) {
            const ModeRegistration_t *e = &k_route_table[i];
            if (e->pred ? e->pred(neutral) : (mode == e->mode)) {
                has_dedicated = true;
                break;
            }
        }

        bool is_special = false;

        for (size_t j = 0; j < n_special; j++) {
            if (known_special_cases[j] == mode) {
                is_special = true;
                break;
            }
        }

        if (has_dedicated && is_special) {
            printf("  FAIL mode %d: in both route table and known_special_cases\n", m);
            ok = false;
        } else if (!has_dedicated && !is_special) {
            printf("  FAIL mode %d: no routing entry and not in known_special_cases\n", m);
            ok = false;
        }
    }

    for (size_t j = 0; j < n_special; j++) {
        if ((int)known_special_cases[j] >= MODE_COUNT) {
            printf("  FAIL known_special_cases[%zu] = %d is out of range [0, MODE_COUNT)\n",
                   j, (int)known_special_cases[j]);
            ok = false;
        }
    }

    Calc_SetMode(saved_mode);
    Calc_SetReturnMode(saved_ret);
    return ok;
}
