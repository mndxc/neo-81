/**
 * @file    ui_graph_zoom.c
 * @brief   ZOOM menu screen handler.
 *
 * All LVGL calls must be made under Platform_LvglLock()/Platform_LvglUnlock() except from
 * cursor_timer_cb (which runs inside lv_task_handler — mutex already held).
 *
 * Cross-module calls: zoom_execute_item() calls functions defined in graph_ui.c
 * and declared in graph_ui.h — Zoom_EnterBox() (case 1) and
 * Zoom_EnterCursorPick() (cases 2, 3, 8).
 */

#include "ui_shared.h"
#include "calculator_core.h"
#include "calc_engine.h"
#include "graph_ui.h"
#include "ui_graph_zoom.h"
#include "ui_menu_screen.h"
#include "graph.h"
#include "graph_ui_range.h"
#include "ui_palette.h"
#include <stdio.h>
#include <string.h>

/*---------------------------------------------------------------------------
 * Constants
 *---------------------------------------------------------------------------*/

#define ZOOM_ITEM_COUNT 8

static const char *const zoom_display_labels[ZOOM_ITEM_COUNT] = {
    "1:Box", "2:Zoom In", "3:Zoom Out", "4:Set Factors",
    "5:Square", "6:Standard", "7:Trig", "8:Integer"};

/*---------------------------------------------------------------------------
 * Module state
 *---------------------------------------------------------------------------*/

static MenuScreen_t s_zoom_ms;

/*---------------------------------------------------------------------------
 * Screen show/hide
 *---------------------------------------------------------------------------*/

void Zoom_ShowScreen(void) { lv_obj_clear_flag(s_zoom_ms.screen, LV_OBJ_FLAG_HIDDEN); }
void Zoom_HideScreen(void) { lv_obj_add_flag(s_zoom_ms.screen, LV_OBJ_FLAG_HIDDEN); }

/*---------------------------------------------------------------------------
 * ZOOM action executor helpers
 *---------------------------------------------------------------------------*/

/* Hide zoom menu, switch to normal mode, show graph canvas, and redraw. */
static void zoom_show_graph(void)
{
    Calc_SetMode(MODE_NORMAL);
    Platform_LvglLock();
    lv_obj_add_flag(s_zoom_ms.screen, LV_OBJ_FLAG_HIDDEN);
    Graph_SetVisible(true);
    Graph_Render();
    Platform_LvglUnlock();
}

/* Open the Zoom Factors editor screen. */
static void zoom_enter_factors(void)
{
    Calc_SetMode(MODE_GRAPH_ZOOM_FACTORS);
    Platform_LvglLock();
    lv_obj_add_flag(s_zoom_ms.screen, LV_OBJ_FLAG_HIDDEN);
    ZoomFactors_Enter();
    Platform_LvglUnlock();
}

/* Standard (p. 3-16, 4-5): -10 to 10 both ways, scales 1, Xres 1; in
 * Param also T from 0 to 2π by π/30. */
static void zoom_standard(void)
{
    Graph_SetWindow(-10.0, 10.0, -10.0, 10.0, 1.0, 1.0, 1.0);
    if (Graph_GetState()->param_mode) Graph_SetParamWindow(0.0, 2.0 * CALC_PI_VALUE, CALC_PI_VALUE / 30.0);
}

/* Trig (p. 3-16): X from -2π to 2π by π/2, Y from -3 to 3 by .25. */
static void zoom_trig(void)
{
    const GraphState_t *gs = Graph_GetState();
    Graph_SetWindow(-2.0 * CALC_PI_VALUE, 2.0 * CALC_PI_VALUE, -3.0, 3.0, CALC_PI_VALUE / 2.0, 0.25, gs->x_res);
}

/* Square (p. 3-16): dots as tall as they are wide, around the same middle;
 * the side whose dots are smaller grows, so all of the old window stays in
 * view. A dot is the window over GRAPH_W-1 (GRAPH_H-1) intervals. */
static void zoom_square(void)
{
    const GraphState_t *gs = Graph_GetState();
    double              dw = (gs->x_max - gs->x_min) / (GRAPH_W - 1);
    double              dh = (gs->y_max - gs->y_min) / (GRAPH_H - 1);
    double              d  = dw > dh ? dw : dh;
    double              xc = (gs->x_max + gs->x_min) * 0.5, xh = d * (GRAPH_W - 1) * 0.5;
    double              yc = (gs->y_max + gs->y_min) * 0.5, yh = d * (GRAPH_H - 1) * 0.5;
    Graph_SetWindow(xc - xh, xc + xh, yc - yh, yc + yh, gs->x_scl, gs->y_scl, gs->x_res);
}

static void zoom_execute_item(uint8_t item_num)
{
    Zoom_Reset();
    switch (item_num) {
    case 1: Zoom_EnterBox(); break;
    case 2: Zoom_EnterCursorPick(1); break; /* Zoom In */
    case 3: Zoom_EnterCursorPick(2); break; /* Zoom Out */
    case 4: zoom_enter_factors(); break;
    case 5:
        zoom_square();
        zoom_show_graph();
        break;
    case 6:
        zoom_standard();
        zoom_show_graph();
        break;
    case 7:
        zoom_trig();
        zoom_show_graph();
        break;
    case 8: Zoom_EnterCursorPick(3); break; /* Integer */
    default:
        Calc_SetMode(MODE_NORMAL);
        Platform_LvglLock();
        lv_obj_add_flag(s_zoom_ms.screen, LV_OBJ_FLAG_HIDDEN);
        Platform_LvglUnlock();
        break;
    }
}

/*---------------------------------------------------------------------------
 * MenuScreen_t descriptor and callbacks
 *---------------------------------------------------------------------------*/

static void zoom_on_select(int idx, lv_obj_t *screen)
{
    (void)screen;
    zoom_execute_item((uint8_t)(idx + 1));
}

static void zoom_on_cancel(lv_obj_t *screen)
{
    (void)screen;
    Zoom_Reset();
    Calc_SetMode(MODE_NORMAL);
    Platform_LvglLock();
    Ui_HideAllScreens();
    Platform_LvglUnlock();
}

/* TOKEN_ZOOM closes without reopening; graph-nav and other menu keys fall
 * through to Input_HandleKey via DefaultExtra. */
static bool zoom_on_extra(Token_t t, MenuScreen_t *ms)
{
    if (t == TOKEN_ZOOM) {
        zoom_on_cancel(NULL);
        return true;
    }
    return MenuScreen_DefaultExtra(t, ms);
}

static const MenuTabDesc_t s_tab = {
    ZOOM_ITEM_COUNT, zoom_display_labels, NULL, zoom_on_select};

static const MenuScreenDesc_t s_desc = {
    .tab_count     = 0,
    .tab_names     = NULL,
    .tab_x         = NULL,
    .default_tab   = 0,
    .title         = "ZOOM",
    .tabs          = &s_tab,
    .left_mode     = 0,
    .right_mode    = 0,
    .on_cancel     = zoom_on_cancel,
    .on_tab_switch = NULL,
    .on_extra      = zoom_on_extra,
};

/*---------------------------------------------------------------------------
 * Initialisation
 *---------------------------------------------------------------------------*/

void Zoom_Init(lv_obj_t *parent)
{
    MenuScreen_Init(&s_zoom_ms, &s_desc, parent);
}

/*---------------------------------------------------------------------------
 * Display helper
 *---------------------------------------------------------------------------*/

void Zoom_UpdateDisplay(void)
{
    MenuScreen_UpdateDisplay(&s_zoom_ms);
}

/*---------------------------------------------------------------------------
 * State helper
 *---------------------------------------------------------------------------*/

void Zoom_Reset(void)
{
    s_zoom_ms.nav.cursor = 0;
    s_zoom_ms.nav.scroll = 0;
}

/*---------------------------------------------------------------------------
 * Token handler
 *---------------------------------------------------------------------------*/

bool Zoom_HandleKey(Token_t t) { return MenuScreen_HandleToken(&s_zoom_ms, t); }
