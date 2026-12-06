/**
 * @file    graph_ui.c
 * @brief   Graph screen UI handlers and helpers (Y=, ZOOM Box and cursor, DRAW cursor).
 *
 * All LVGL calls must be made under Platform_LvglLock()/Platform_LvglUnlock() except from
 * cursor_timer_cb (which runs inside lv_task_handler — mutex already held).
 */

#include "graph_ui.h"
#include "graph_ui_cursor.h"
#include "graph_ui_range.h"
#include "key_text.h"
#include "ui_param_yeq.h"
#include "ui_graph_zoom.h"
#include "ui_draw.h"
#include "ui_error.h"
#include "ui_shared.h"
#include "calculator_core.h"
#include "app_common.h"
#include "graph.h"
#include "graph_draw.h"
#include "expr_util.h"
#include "calc_engine.h"
#include <math.h>
#include "ui_palette.h"
#include "lvgl.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/*
 * Owns:     Y= editor state (YeqEditorState_t s_yeq), LVGL screen objects for
 *           graph modes (ui_graph_yeq_screen, zoom box overlays), and key
 *           dispatch for MODE_GRAPH_YEQ, MODE_GRAPH_RANGE, MODE_GRAPH_ZOOM_FACTORS.
 * Not owns: Pixel canvas, coordinate transforms, or RPN evaluation (graph.c);
 *           range/zoom parameter storage (GraphState_t in graph.c).
 * Locks:    All LVGL-calling helpers require Platform_LvglLock() from the caller.
 *           cursor_timer_cb must NOT acquire Platform_LvglLock() — called from LVGL
 *           timer; mutex is already held (docs/GOTCHAS.md #4).
 */

/*---------------------------------------------------------------------------
 * Private types
 *---------------------------------------------------------------------------*/

typedef struct {
    uint8_t selected;   /**< Which Y= row is active (0-based). */
    uint8_t cursor_pos; /**< Byte offset into the Y= expression string; LEFT/RIGHT step
                          *   by UTF-8 character, not by byte (π=2B, √=3B). */
    bool    on_equal;   /**< True when cursor sits on the '=' sign; edits are blocked. */
} YeqEditorState_t;

/*---------------------------------------------------------------------------
 * LVGL object pointers — screen pointers are non-static (extern in headers)
 *---------------------------------------------------------------------------*/

/* Screen pointer — private to graph_ui.c; accessed externally via Graph_*YeqScreen() */
static lv_obj_t *ui_graph_yeq_screen = NULL;
/* ui_graph_zoom_screen defined in ui_graph_zoom.c */
/* ui_graph_range_screen and ui_graph_zoom_factors_screen defined in graph_ui_range.c */

/* Y= editor labels and cursor */
static lv_obj_t *ui_lbl_yeq_name[GRAPH_NUM_EQ];
static lv_obj_t *ui_lbl_yeq_equal[GRAPH_NUM_EQ];
static lv_obj_t *ui_lbl_yeq_eq[GRAPH_NUM_EQ];
static lv_obj_t *yeq_cursor_box   = NULL;
static lv_obj_t *yeq_cursor_inner = NULL;

/* ZOOM FACTORS labels and cursor in graph_ui_range.c */

/*---------------------------------------------------------------------------
 * State instances
 *---------------------------------------------------------------------------*/

static YeqEditorState_t s_yeq = {0};
/* ZoomMenuState_t s_zoom in ui_graph_zoom.c */
/* RangeEditorState_t s_range and ZoomFactorsState_t s_zf in graph_ui_range.c */

/*---------------------------------------------------------------------------
 * Forward declarations for static helpers
 *---------------------------------------------------------------------------*/

static bool yeq_cursor_move(Token_t t);
static bool yeq_row_switch(Token_t t);
static void yeq_del_at_cursor(void);
static void yeq_edited(void);

/*---------------------------------------------------------------------------
 * Screen show/hide/visibility — caller must hold Platform_LvglLock()
 *---------------------------------------------------------------------------*/

/* Caller must hold Platform_LvglLock(). */
void Graph_ShowYeqScreen(void) { lv_obj_clear_flag(ui_graph_yeq_screen, LV_OBJ_FLAG_HIDDEN); }
/* Caller must hold Platform_LvglLock(). */
void Graph_HideYeqScreen(void) { lv_obj_add_flag(ui_graph_yeq_screen, LV_OBJ_FLAG_HIDDEN); }
/* Caller must hold Platform_LvglLock(). */
bool Graph_IsYeqScreenVisible(void)
{
    return ui_graph_yeq_screen != NULL &&
           !lv_obj_has_flag(ui_graph_yeq_screen, LV_OBJ_FLAG_HIDDEN);
}

/*---------------------------------------------------------------------------
 * Initialisation helpers (one per screen)
 *---------------------------------------------------------------------------*/

static void ui_init_yeq_screen(lv_obj_t *parent)
{
    ui_graph_yeq_screen = lv_obj_create(parent);
    lv_obj_set_size(ui_graph_yeq_screen, DISPLAY_W, DISPLAY_H);
    lv_obj_set_pos(ui_graph_yeq_screen, 0, 0);
    lv_obj_set_style_bg_color(ui_graph_yeq_screen,
                              lv_color_hex(COLOR_BLACK), 0);
    lv_obj_set_style_border_width(ui_graph_yeq_screen, 0, 0);
    lv_obj_set_style_pad_all(ui_graph_yeq_screen, 0, 0);
    lv_obj_clear_flag(ui_graph_yeq_screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(ui_graph_yeq_screen, LV_OBJ_FLAG_HIDDEN);

    const char *eq_row_names[] = {"Y\xe2\x82\x81", "Y\xe2\x82\x82", "Y\xe2\x82\x83", "Y\xe2\x82\x84"};
    for (int i = 0; i < GRAPH_NUM_EQ; i++) {
        int32_t row_y      = 4 + i * 26;
        ui_lbl_yeq_name[i] = lv_label_create(ui_graph_yeq_screen);
        lv_obj_set_pos(ui_lbl_yeq_name[i], 4, row_y);
        lv_obj_set_style_text_font(ui_lbl_yeq_name[i], &jetbrains_mono_24, 0);
        lv_obj_set_style_text_color(ui_lbl_yeq_name[i],
                                    lv_color_hex(COLOR_WHITE), 0);
        lv_label_set_text(ui_lbl_yeq_name[i], eq_row_names[i]);

        ui_lbl_yeq_equal[i] = lv_label_create(ui_graph_yeq_screen);
        lv_obj_set_pos(ui_lbl_yeq_equal[i], 31, row_y); /* Shifted right from name */
        lv_obj_set_style_text_font(ui_lbl_yeq_equal[i], &jetbrains_mono_24, 0);
        lv_obj_set_style_text_color(ui_lbl_yeq_equal[i],
                                    lv_color_hex(COLOR_WHITE), 0);
        lv_label_set_text(ui_lbl_yeq_equal[i], "=");

        ui_lbl_yeq_eq[i] = lv_label_create(ui_graph_yeq_screen);
        lv_obj_set_pos(ui_lbl_yeq_eq[i], 44, row_y);
        lv_obj_set_width(ui_lbl_yeq_eq[i], DISPLAY_W - 48);
        lv_obj_set_style_text_font(ui_lbl_yeq_eq[i], &jetbrains_mono_24, 0);
        lv_obj_set_style_text_color(ui_lbl_yeq_eq[i],
                                    lv_color_hex(COLOR_WHITE), 0);
        lv_label_set_long_mode(ui_lbl_yeq_eq[i], LV_LABEL_LONG_WRAP);
        lv_label_set_text(ui_lbl_yeq_eq[i], "");
    }

    Ui_CreateCursorBox(ui_graph_yeq_screen, true, &yeq_cursor_box, &yeq_cursor_inner);
}


/*---------------------------------------------------------------------------
 * Initialisation
 *---------------------------------------------------------------------------*/

/**
 * @brief Creates the Y=, RANGE, ZOOM, ZOOM FACTORS screens and graph canvas.
 *        Called once from StartCalcCoreTask under Platform_LvglLock().
 */
void GraphUi_Init(void)
{
    lv_obj_t *scr = lv_scr_act();

    ui_init_yeq_screen(scr);
    ParamYeq_Init(scr);
    Range_Init(scr);   /* RANGE + ZOOM FACTORS (graph_ui_range.c) */
    Zoom_Init(scr);

    /* Init graph canvas */
    Graph_Init(scr);
}

/*---------------------------------------------------------------------------
 * Display update helpers (some non-static — called from calculator_core.c)
 *---------------------------------------------------------------------------*/


/**
 * @brief Reflows Y= row positions after equation text changes.
 *        Must be called under Platform_LvglLock().
 */
void Yeq_ReflowRows(void)
{
    lv_obj_update_layout(ui_graph_yeq_screen);
    int32_t y = 4;
    for (int i = 0; i < GRAPH_NUM_EQ; i++) {
        lv_obj_set_pos(ui_lbl_yeq_name[i], 4, y);
        lv_obj_set_pos(ui_lbl_yeq_equal[i], 31, y);
        lv_obj_set_pos(ui_lbl_yeq_eq[i], 44, y);
        int32_t h = lv_obj_get_height(ui_lbl_yeq_eq[i]);
        if (h < 26) h = 26;
        y += h + 2;
    }
}

/**
 * @brief Positions the Y= equation editor cursor.
 *        Called from cursor_timer_cb — must NOT call Platform_LvglLock().
 */
void Yeq_UpdateCursor(void)
{
    if (yeq_cursor_box == NULL) return;
    if (s_yeq.on_equal) {
        Ui_RenderCursor(yeq_cursor_box, yeq_cursor_inner,
                        ui_lbl_yeq_equal[s_yeq.selected], 0,
                        Calc_GetCursorVisible(), Calc_GetMode(), Calc_GetInsertMode());
    } else {
        if (ui_lbl_yeq_eq[s_yeq.selected] == NULL) return;
        const char *txt       = lv_label_get_text(ui_lbl_yeq_eq[s_yeq.selected]);
        uint32_t    glyph_pos = ExprUtil_Utf8ByteToGlyph(txt, s_yeq.cursor_pos);
        Ui_RenderCursor(yeq_cursor_box, yeq_cursor_inner,
                        ui_lbl_yeq_eq[s_yeq.selected], glyph_pos,
                        Calc_GetCursorVisible(), Calc_GetMode(), Calc_GetInsertMode());
    }
}


/* Highlights the active Y= row label in yellow; all others are white. */
static void yeq_update_highlight(void)
{
    for (uint8_t i = 0; i < GRAPH_NUM_EQ; i++) {
        /* Name is yellow if selected row, white otherwise */
        lv_color_t name_col = (i == s_yeq.selected) ? lv_color_hex(COLOR_YELLOW)
                                                    : lv_color_hex(COLOR_WHITE);
        lv_obj_set_style_text_color(ui_lbl_yeq_name[i], name_col, 0);

        /* Equal sign is amber if enabled, inactive grey if disabled */
        lv_color_t eq_col = Graph_GetState()->enabled[i] ? lv_color_hex(COLOR_AMBER)
                                                         : lv_color_hex(COLOR_GREY_INACTIVE);
        lv_obj_set_style_text_color(ui_lbl_yeq_equal[i], eq_col, 0);
    }
}


/*---------------------------------------------------------------------------
 * Graph/menu state helpers
 *---------------------------------------------------------------------------*/

static uint8_t find_first_active_eq(void)
{
    for (uint8_t i = 0; i < GRAPH_NUM_EQ; i++) {
        if (strlen(Graph_GetState()->equations[i]) > 0 && Graph_GetState()->enabled[i])
            return i;
    }
    return 0;
}


/* Enter ZBox rubber-band selection mode.
 * Kept here (not in ui_graph_zoom.c) because it transitions into MODE_GRAPH_ZBOX,
 * which is owned by ZBox_HandleKey in this file. Declared in graph_ui.h. */
void Zoom_EnterBox(void)
{
    Graph_ResetZBox();
    Calc_SetMode(MODE_GRAPH_ZBOX);
    Platform_LvglLock();
    Zoom_HideScreen();
    Graph_SetVisible(true);
    const ZBoxState_t *zb = Graph_GetZBoxState();
    Graph_DrawZBox(zb->px, zb->py, 0, 0, false);
    Platform_LvglUnlock();
}

/* Which zoom operation the cursor-pick mode was entered for. */
static uint8_t s_zoom_cursor_op = 0;

/* Enter single-point cursor-pick mode for Zoom In (op=1), Zoom Out (op=2), or
 * Integer (op=3).  Reuses the ZBox pixel cursor state (px, py) and draw call for
 * the crosshair; corner1_set is always false so no rectangle is drawn.
 * Kept here (not in ui_graph_zoom.c) because it transitions into
 * MODE_GRAPH_ZOOM_CURSOR, which is owned by ZoomCursor_HandleKey below. */
void Zoom_EnterCursorPick(uint8_t op)
{
    s_zoom_cursor_op = op;
    Graph_ResetZBox();  /* px = GRAPH_W/2, py = GRAPH_H/2, corner1_set = false */
    Calc_SetMode(MODE_GRAPH_ZOOM_CURSOR);
    Platform_LvglLock();
    Zoom_HideScreen();
    Graph_SetVisible(true);
    Graph_Render();
    const ZBoxState_t *zb = Graph_GetZBoxState();
    Graph_DrawZBox(zb->px, zb->py, 0, 0, false);
    Platform_LvglUnlock();
}

/*---------------------------------------------------------------------------
 * DRAW cursor-pick state and entry function
 *---------------------------------------------------------------------------*/

typedef struct {
    uint8_t op;           /* 2=Line(, 3=PT-On(, 4=PT-Off(, 5=PT-Chg( */
    bool    first_picked; /* Line( only: first point already picked */
    int32_t px1, py1;     /* pixel coords of first picked point */
} DrawCursorState_t;

static DrawCursorState_t s_draw_cursor;

void Draw_EnterCursorPick(uint8_t op)
{
    s_draw_cursor.op           = op;
    s_draw_cursor.first_picked = false;
    Graph_ResetZBox();
    Calc_SetMode(MODE_GRAPH_DRAW_CURSOR);
    Platform_LvglLock();
    Draw_HideScreen();
    Graph_SetVisible(true);
    Graph_Render();
    const ZBoxState_t *zb = Graph_GetZBoxState();
    Graph_DrawLineCursor(zb->px, zb->py, false, 0, 0);
    Platform_LvglUnlock();
}


/*---------------------------------------------------------------------------
 * Y= helpers called from calculator_core.c
 *---------------------------------------------------------------------------*/

/** Sync all Y= equation labels from graph_state after a persist load.
 *  Caller must hold Platform_LvglLock(). */
void Yeq_SyncLabels(void)
{
    for (int i = 0; i < GRAPH_NUM_EQ; i++)
        lv_label_set_text(ui_lbl_yeq_eq[i], Graph_GetState()->equations[i]);
    yeq_update_highlight();
}

/**
 * @brief Insert @p ins into the active Y= equation at the cursor, restore
 *        the Y= screen, and update the display.  Called from Ui_MenuInsertText,
 *        math_menu_insert, and test_menu_insert in calculator_core.c when the
 *        return mode is MODE_GRAPH_YEQ.
 *
 * Sets current_mode = MODE_GRAPH_YEQ and acquires Platform_LvglLock() internally.
 */
void Yeq_Insert(const char *ins)
{
    Calc_SetMode(MODE_GRAPH_YEQ);
    char  *eq      = Graph_GetEquationBuf(s_yeq.selected);
    size_t ins_len = strlen(ins);
    size_t eq_len  = strlen(eq);
    if (eq_len + ins_len < 63) {
        memmove(&eq[s_yeq.cursor_pos + ins_len], &eq[s_yeq.cursor_pos],
                eq_len - s_yeq.cursor_pos + 1);
        memcpy(&eq[s_yeq.cursor_pos], ins, ins_len);
        s_yeq.cursor_pos += (uint8_t)ins_len;
    }
    Platform_LvglLock();
    lv_obj_clear_flag(ui_graph_yeq_screen, LV_OBJ_FLAG_HIDDEN);
    Platform_LvglUnlock();
    yeq_edited();
}

void Yeq_OpenAt(uint8_t row, uint16_t offset)
{
    s_yeq.selected = row;
    Ui_NavTo(MODE_GRAPH_YEQ);   /* the cursor at the end */
    size_t len       = strlen(Graph_GetEquationBuf(row));
    s_yeq.cursor_pos = (uint8_t)(offset < len ? offset : len);
    Platform_LvglLock();
    Yeq_UpdateCursor();
    Platform_LvglUnlock();
}

/*---------------------------------------------------------------------------
 * Errors that stop graphing
 *---------------------------------------------------------------------------*/

static GraphPlotError_t s_plot_error;

/* Goto Error: the function in error, in the Y= editor graphing uses. */
static void plot_error_goto(void)
{
    if (Graph_GetState()->param_mode) ParamYeq_OpenAt((uint8_t)s_plot_error.row, s_plot_error.offset);
    else Yeq_OpenAt((uint8_t)s_plot_error.row, s_plot_error.offset);
}

void Graph_ShowPlotError(void)
{
    if (!Graph_TakePlotError(&s_plot_error)) return;
    Platform_LvglLock();
    Ui_HideAllScreens();
    Graph_SetActive(false);
    Platform_LvglUnlock();
    Error_OpenGoto(s_plot_error.err, s_plot_error.row >= 0 ? plot_error_goto : NULL);
}

/*---------------------------------------------------------------------------
 * Ui_NavTo — navigates to a graph-related screen from any current mode
 *---------------------------------------------------------------------------*/

/**
 * @brief Navigates to a graph-related screen from any current mode.
 *
 * Handles all hide/show/state-reset logic in one place.
 * Pass MODE_NORMAL to press GRAPH: renders the graph canvas.
 */
void Ui_NavTo(CalcMode_t target)
{
    Platform_LvglLock();
    Ui_HideAllScreens();
    Calc_SetMode(target);

    switch (target) {
    case MODE_GRAPH_YEQ:
        Graph_SetActive(false);
        s_yeq.on_equal   = false;
        s_yeq.cursor_pos = (uint8_t)strlen(Graph_GetEquationBuf(s_yeq.selected));
        lv_obj_clear_flag(ui_graph_yeq_screen, LV_OBJ_FLAG_HIDDEN);
        for (int i = 0; i < GRAPH_NUM_EQ; i++)
            lv_label_set_text(ui_lbl_yeq_eq[i], Graph_GetState()->equations[i]);
        yeq_update_highlight();
        Yeq_ReflowRows();
        Yeq_UpdateCursor();
        break;

    case MODE_GRAPH_RANGE:
        Graph_SetActive(false);
        Range_Enter();
        break;

    case MODE_GRAPH_ZOOM:
        Graph_SetActive(false);
        Zoom_Reset();
        Zoom_ShowScreen();
        Zoom_UpdateDisplay();
        break;

    case MODE_NORMAL:  /* fall-through from sub-modes that don't use free cursor */
        Graph_SetActive(true);
        Graph_SetVisible(true);
        Graph_Render();
        break;

    case MODE_GRAPH_FREE_CURSOR: {
        Graph_SetActive(true);
        Graph_SetVisible(true);
        GraphCursor_Hide(true);   /* no cursor until an arrow key (p. 3-9) */
        break;
    }

    case MODE_GRAPH_TRACE: {
        const GraphState_t *gs_tr  = Graph_GetState();
        uint8_t             eq_idx = 0;
        double              trace_x;
        Graph_SetActive(true);
        if (gs_tr->param_mode) {
            for (uint8_t i = 0; i < GRAPH_NUM_PARAM; i++) {
                if (gs_tr->param_enabled[i] &&
                    strlen(gs_tr->param_x[i]) > 0 &&
                    strlen(gs_tr->param_y[i]) > 0) {
                    eq_idx = i;
                    break;
                }
            }
        } else {
            eq_idx = find_first_active_eq();
        }
        trace_x = GraphCursor_TraceMiddle();
        Graph_SetTraceEqIdx(eq_idx);
        Graph_SetTraceX(trace_x);
        Graph_SetVisible(true);
        Graph_DrawTrace(trace_x, eq_idx);
        break;
    }

    case MODE_GRAPH_PARAM_YEQ:
        Graph_SetActive(false);
        ParamYeq_Enter();
        break;

    default:
        break;
    }
    Platform_LvglUnlock();
}

/*---------------------------------------------------------------------------
 * Per-mode token handlers
 *---------------------------------------------------------------------------*/

/**
 * @brief Handles cursor navigation tokens within the Y= editor.
 *
 * Covers: LEFT, RIGHT, UP, DOWN, DEL, CLEAR, ENTER, INS, and graph
 * navigation keys (RANGE, ZOOM, TRACE, GRAPH, Y_EQUALS).
 *
 * @return true if the token was consumed, false otherwise.
 */
/* Cursor movement within the current equation: LEFT, RIGHT, INS. */
static bool yeq_cursor_move(Token_t t)
{
    char   *eq     = Graph_GetEquationBuf(s_yeq.selected);
    uint8_t eq_len = (uint8_t)strlen(eq);
    switch (t) {
    case TOKEN_LEFT:
        if (s_yeq.on_equal) return true;
        if (s_yeq.cursor_pos > 0) {
            if (ExprUtil_MatrixTokenSizeBefore(eq, s_yeq.cursor_pos) == 3) {
                s_yeq.cursor_pos -= 3;
            } else {
                do {
                    s_yeq.cursor_pos--;
                } while (s_yeq.cursor_pos > 0 &&
                         ((uint8_t)eq[s_yeq.cursor_pos] & 0xC0) == 0x80);
            }
        } else {
            s_yeq.on_equal = true;
        }
        break;
    case TOKEN_RIGHT:
        if (s_yeq.on_equal) {
            s_yeq.on_equal   = false;
            s_yeq.cursor_pos = 0;
        } else if (s_yeq.cursor_pos < eq_len) {
            uint8_t mat = ExprUtil_MatrixTokenSizeAt(eq, s_yeq.cursor_pos, eq_len);
            if (mat) {
                s_yeq.cursor_pos += mat;
            } else {
                uint8_t step = ExprUtil_Utf8CharSize(&eq[s_yeq.cursor_pos]);
                s_yeq.cursor_pos += step ? step : 1;
            }
            if (s_yeq.cursor_pos > eq_len) s_yeq.cursor_pos = eq_len;
        }
        break;
    case TOKEN_INS:
        Calc_SetInsertMode(!Calc_GetInsertMode());
        break;
    default:
        return false;
    }
    Platform_LvglLock();
    Yeq_UpdateCursor();
    Platform_LvglUnlock();
    return true;
}

/* Row switching between Y1–Y4 equations: UP, DOWN, ENTER. */
static bool yeq_row_switch(Token_t t)
{
    switch (t) {
    case TOKEN_UP:
        if (s_yeq.selected > 0) s_yeq.selected--;
        if (!s_yeq.on_equal)
            s_yeq.cursor_pos = strlen(Graph_GetState()->equations[s_yeq.selected]);
        break;
    case TOKEN_ENTER:
        if (s_yeq.on_equal) {
            Graph_SetEquationEnabled(s_yeq.selected, !Graph_GetState()->enabled[s_yeq.selected]);
            Platform_LvglLock();
            yeq_update_highlight();
            Platform_LvglUnlock();
            return true;
        }
        __attribute__((fallthrough));
    case TOKEN_DOWN:
        if (s_yeq.selected < GRAPH_NUM_EQ - 1) s_yeq.selected++;
        if (!s_yeq.on_equal)
            s_yeq.cursor_pos = strlen(Graph_GetState()->equations[s_yeq.selected]);
        break;
    default:
        return false;
    }
    Platform_LvglLock();
    yeq_update_highlight();
    Yeq_ReflowRows();
    Yeq_UpdateCursor();
    Platform_LvglUnlock();
    return true;
}

/* After any change to the function being edited: show it, and select it
 * when it has something in it, unselect it when it is empty ("When you enter
 * or edit a function, it is selected automatically. When you clear a
 * function, it is unselected.", p. 3-4). Every edit goes through here. */
static void yeq_edited(void)
{
    const char *eq = Graph_GetEquationBuf(s_yeq.selected);
    Graph_SetEquationEnabled(s_yeq.selected, eq[0] != '\0');
    Platform_LvglLock();
    lv_label_set_text(ui_lbl_yeq_eq[s_yeq.selected], eq);
    yeq_update_highlight();
    Yeq_ReflowRows();
    Yeq_UpdateCursor();
    Platform_LvglUnlock();
}

/* Delete the character immediately before the cursor in the current equation. */
static void yeq_del_at_cursor(void)
{
    char   *eq     = Graph_GetEquationBuf(s_yeq.selected);
    uint8_t eq_len = (uint8_t)strlen(eq);
    if (s_yeq.cursor_pos == 0) return;
    uint8_t prev;
    uint8_t mat = ExprUtil_MatrixTokenSizeBefore(eq, s_yeq.cursor_pos);
    if (mat) {
        prev = s_yeq.cursor_pos - mat;
    } else {
        prev = s_yeq.cursor_pos;
        do {
            prev--;
        } while (prev > 0 && ((uint8_t)eq[prev] & 0xC0) == 0x80);
    }
    memmove(&eq[prev], &eq[s_yeq.cursor_pos], eq_len - s_yeq.cursor_pos + 1);
    s_yeq.cursor_pos = prev;
    yeq_edited();
}

static bool handle_yeq_navigation(Token_t t)
{
    char *eq = Graph_GetEquationBuf(s_yeq.selected);
    switch (t) {
    case TOKEN_GRAPH: Ui_NavTo(MODE_GRAPH_FREE_CURSOR); return true;
    case TOKEN_RANGE: Ui_NavTo(MODE_GRAPH_RANGE); return true;
    case TOKEN_ZOOM:
        Zoom_Reset();
        Ui_NavTo(MODE_GRAPH_ZOOM);
        return true;
    case TOKEN_TRACE: Ui_NavTo(MODE_GRAPH_TRACE); return true;
    case TOKEN_Y_EQUALS:
        Calc_SetMode(MODE_NORMAL);
        Platform_LvglLock();
        Ui_HideAllScreens();
        Platform_LvglUnlock();
        return true;
    case TOKEN_CLEAR:
        eq[0]            = '\0';
        s_yeq.cursor_pos = 0;
        yeq_edited();
        return true;
    case TOKEN_DEL: yeq_del_at_cursor(); return true;
    default:
        return yeq_cursor_move(t) || yeq_row_switch(t);
    }
}

/**
 * @brief Handles character and token insertion tokens within the Y= editor.
 *
 * Covers: digit keys, operator keys, function keys (sin/cos/etc.), letter
 * keys (ALPHA layer), and other tokens that append text to the equation.
 *
 * @return true if the token was consumed, false otherwise.
 */
static bool handle_yeq_insertion(Token_t t)
{
    char   *eq     = Graph_GetEquationBuf(s_yeq.selected);
    uint8_t eq_len = (uint8_t)strlen(eq);
    if (t == TOKEN_MATRX || t == TOKEN_MTRX_A || t == TOKEN_MTRX_B || t == TOKEN_MTRX_C)
        return true;   /* matrices are not allowed in Y= */
    const char *append = (t == TOKEN_X_T) ? "X" : KeyText_Insert(t);
    if (append == NULL) return false;

    if (append != NULL && !s_yeq.on_equal) {
        size_t  slen      = strlen(append);
        uint8_t eq_len_u8 = (uint8_t)eq_len;
        if (slen == 1) {
            ExprUtil_InsertChar(eq, &eq_len_u8, &s_yeq.cursor_pos, 63, Calc_GetInsertMode(), append[0]);
        } else if (eq_len_u8 + (uint8_t)slen < 63) {
            ExprUtil_InsertStr(eq, &eq_len_u8, &s_yeq.cursor_pos, 63, append);
        } else {
            return true;
        }
        yeq_edited();
    }
    return true;
}

bool Yeq_HandleKey(Token_t t)
{
    if (s_yeq.cursor_pos > (uint8_t)strlen(Graph_GetState()->equations[s_yeq.selected]))
        s_yeq.cursor_pos = (uint8_t)strlen(Graph_GetState()->equations[s_yeq.selected]);

    if (handle_yeq_navigation(t)) {
        Platform_LvglLock();
        Ui_UpdateStatusBar();
        Platform_LvglUnlock();
        return true;
    }

    /* Menu-open tokens handled inline */
    if (t == TOKEN_MATH) {
        Ui_MenuOpen(TOKEN_MATH, MODE_GRAPH_YEQ);
        return true;
    }
    if (t == TOKEN_TEST) {
        Ui_MenuOpen(TOKEN_TEST, MODE_GRAPH_YEQ);
        return true;
    }
    if (t == TOKEN_VARS) {
        Ui_MenuOpen(TOKEN_VARS, MODE_GRAPH_YEQ);
        return true;
    }
    if (t == TOKEN_Y_VARS) {
        Ui_MenuOpen(TOKEN_Y_VARS, MODE_GRAPH_YEQ);
        return true;
    }

    if (handle_yeq_insertion(t)) {
        Platform_LvglLock();
        Ui_UpdateStatusBar();
        Yeq_UpdateCursor();
        Platform_LvglUnlock();
        return true;
    }

    Platform_LvglLock();
    Ui_UpdateStatusBar();
    Yeq_UpdateCursor();
    Platform_LvglUnlock();
    return true;
}

/* The arrow keys move the pixel cursor that ZOOM Box, Zoom In/Out and the
 * DRAW commands share (ZBoxState_t px, py): one pixel, inside the screen.
 * Returns false for any other key. */
static bool pixel_cursor_arrow(Token_t t)
{
    const ZBoxState_t *zb = Graph_GetZBoxState();
    int32_t            px = zb->px, py = zb->py;
    switch (t) {
    case TOKEN_LEFT:
        if (px > 0) px--;
        break;
    case TOKEN_RIGHT:
        if (px < GRAPH_W - 1) px++;
        break;
    case TOKEN_UP:
        if (py > 0) py--;
        break;
    case TOKEN_DOWN:
        if (py < GRAPH_H - 1) py++;
        break;
    default: return false;
    }
    Graph_SetZBoxCursorPos(px, py);
    return true;
}

bool ZBox_HandleKey(Token_t t)
{
    if (pixel_cursor_arrow(t)) {
        const ZBoxState_t *zb = Graph_GetZBoxState();
        Platform_LvglLock();
        Graph_DrawZBox(zb->px, zb->py, zb->px1, zb->py1, zb->corner1_set);
        Platform_LvglUnlock();
        return true;
    }
    switch (t) {
    case TOKEN_ENTER: {
        const ZBoxState_t *zb = Graph_GetZBoxState();
        if (!zb->corner1_set) {
            Graph_SetZBoxCorner1(zb->px, zb->py);
            zb = Graph_GetZBoxState();
            Platform_LvglLock();
            Graph_DrawZBox(zb->px, zb->py, zb->px1, zb->py1, zb->corner1_set);
            Platform_LvglUnlock();
        } else {
            int32_t x_lo = zb->px1 < zb->px ? zb->px1 : zb->px;
            int32_t x_hi = zb->px1 < zb->px ? zb->px : zb->px1;
            int32_t y_lo = zb->py1 < zb->py ? zb->py1 : zb->py;
            int32_t y_hi = zb->py1 < zb->py ? zb->py : zb->py1;
            if (x_hi > x_lo && y_hi > y_lo) {
                const GraphState_t *gs        = Graph_GetState();
                double              x_range   = gs->x_max - gs->x_min;
                double              y_range   = gs->y_max - gs->y_min;
                double              new_x_min = gs->x_min + (double)x_lo / (double)(GRAPH_W - 1) * x_range;
                double              new_x_max = gs->x_min + (double)x_hi / (double)(GRAPH_W - 1) * x_range;
                double              new_y_max = gs->y_max - (double)y_lo / (double)(GRAPH_H - 1) * y_range;
                double              new_y_min = gs->y_max - (double)y_hi / (double)(GRAPH_H - 1) * y_range;
                Graph_SetWindow(new_x_min, new_x_max, new_y_min, new_y_max,
                                gs->x_scl, gs->y_scl, gs->x_res);
            }
            Calc_SetMode(MODE_NORMAL);
            Graph_ClearZBoxCorner1();
            Platform_LvglLock();
            Graph_ClearTrace();
            Graph_Render();
            Platform_LvglUnlock();
        }
        return true;
    }
    case TOKEN_CLEAR:
        Graph_ClearZBoxCorner1();
        Calc_SetMode(MODE_NORMAL);
        Platform_LvglLock();
        Ui_HideAllScreens();
        Platform_LvglUnlock();
        return true;
    case TOKEN_ZOOM:
        Graph_ClearZBoxCorner1();
        Ui_NavTo(MODE_GRAPH_FREE_CURSOR);
        return true;
    case TOKEN_GRAPH:
        Graph_ClearZBoxCorner1();
        Ui_NavTo(MODE_GRAPH_FREE_CURSOR);
        return true;
    case TOKEN_Y_EQUALS:
        Graph_ClearZBoxCorner1();
        Ui_NavTo(MODE_GRAPH_YEQ);
        return true;
    case TOKEN_RANGE:
        Graph_ClearZBoxCorner1();
        Ui_NavTo(MODE_GRAPH_RANGE);
        return true;
    case TOKEN_TRACE:
        Graph_ClearZBoxCorner1();
        Ui_NavTo(MODE_GRAPH_TRACE);
        return true;
    default:
        Graph_ClearZBoxCorner1();
        Ui_NavTo(MODE_NORMAL);
        return false; /* fall through to main switch */
    }
}

/* A window @p w wide and @p h tall with (x, y) on the middle dot
 * (GRAPH_W/2, GRAPH_H/2): the cursor there is exactly on the point. */
static void zoom_window_at(double x, double y, double w, double h)
{
    const GraphState_t *gs    = Graph_GetState();
    double              x_min = x - w * (GRAPH_W / 2) / (GRAPH_W - 1);
    double              y_max = y + h * (GRAPH_H / 2) / (GRAPH_H - 1);
    Graph_SetWindow(x_min, x_min + w, y_max - h, y_max, gs->x_scl, gs->y_scl, gs->x_res);
}

bool ZoomCursor_HandleKey(Token_t t)
{
    if (pixel_cursor_arrow(t)) {
        const ZBoxState_t *zb = Graph_GetZBoxState();
        Platform_LvglLock();
        Graph_DrawZBox(zb->px, zb->py, 0, 0, false);
        Platform_LvglUnlock();
        return true;
    }
    switch (t) {
    case TOKEN_ENTER: {
        const ZBoxState_t  *zb = Graph_GetZBoxState();
        int32_t             px = zb->px, py = zb->py;
        const GraphState_t *gs      = Graph_GetState();
        double              x_range = gs->x_max - gs->x_min;
        double              y_range = gs->y_max - gs->y_min;
        double              cx      = gs->x_min + (double)px / (double)(GRAPH_W - 1) * x_range;
        double              cy      = gs->y_max - (double)py / (double)(GRAPH_H - 1) * y_range;
        /* The new window puts the picked point on the middle dot. */
        switch (s_zoom_cursor_op) {
        case 1: /* Zoom In (p. 3-13): smaller by XFact, YFact */
            zoom_window_at(cx, cy, x_range / ZoomFactors_GetX(), y_range / ZoomFactors_GetY());
            break;
        case 2: /* Zoom Out (p. 3-14): larger by XFact, YFact */
            zoom_window_at(cx, cy, x_range * ZoomFactors_GetX(), y_range * ZoomFactors_GetY());
            break;
        case 3: /* Integer (p. 3-16): every dot 1 wide and 1 tall, so each dot's
                 * middle is an integer, around the picked point rounded */
            zoom_window_at(round(cx), round(cy), GRAPH_W - 1, GRAPH_H - 1);
            Graph_SetWindow(gs->x_min, gs->x_max, gs->y_min, gs->y_max, 10.0, 10.0, gs->x_res);
            break;
        default: break;
        }
        /* The picked point is now the middle of the graph, and the cursor
         * with it: ENTER again zooms again at the same point (p. 3-13). */
        Graph_SetZBoxCursorPos(GRAPH_W / 2, GRAPH_H / 2);
        Platform_LvglLock();
        Graph_Render();
        Graph_DrawZBox(GRAPH_W / 2, GRAPH_H / 2, 0, 0, false);
        Platform_LvglUnlock();
        return true;
    }
    case TOKEN_CLEAR:
        Calc_SetMode(MODE_NORMAL);
        Platform_LvglLock();
        Ui_HideAllScreens();
        Platform_LvglUnlock();
        return true;
    case TOKEN_ZOOM:
        Zoom_Reset();
        Ui_NavTo(MODE_GRAPH_ZOOM);
        return true;
    case TOKEN_GRAPH:
        Ui_NavTo(MODE_GRAPH_FREE_CURSOR);
        return true;
    case TOKEN_Y_EQUALS:
        Ui_NavTo(MODE_GRAPH_YEQ);
        return true;
    case TOKEN_RANGE:
        Ui_NavTo(MODE_GRAPH_RANGE);
        return true;
    case TOKEN_TRACE:
        Ui_NavTo(MODE_GRAPH_TRACE);
        return true;
    default:
        Calc_SetMode(MODE_NORMAL);
        Platform_LvglLock();
        Ui_HideAllScreens();
        Platform_LvglUnlock();
        return false;
    }
}

bool DrawCursor_HandleKey(Token_t t)
{
    const uint16_t draw_white = 0xFFFF;

    if (pixel_cursor_arrow(t)) {
        const ZBoxState_t *zb = Graph_GetZBoxState();
        Platform_LvglLock();
        Graph_DrawLineCursor(zb->px, zb->py,
                             s_draw_cursor.op == 2 && s_draw_cursor.first_picked,
                             s_draw_cursor.px1, s_draw_cursor.py1);
        Platform_LvglUnlock();
        return true;
    }
    switch (t) {
    case TOKEN_ENTER: {
        const ZBoxState_t *zb = Graph_GetZBoxState();
        int32_t            px = zb->px, py = zb->py;

        if (s_draw_cursor.op == 2) { /* Line( — two picks */
            if (!s_draw_cursor.first_picked) {
                s_draw_cursor.first_picked = true;
                s_draw_cursor.px1          = px;
                s_draw_cursor.py1          = py;
            } else {
                if (Graph_BeginDrawing())
                    Graph_DrawLine(s_draw_cursor.px1, s_draw_cursor.py1, px, py, draw_white);
                s_draw_cursor.first_picked = false;
                Platform_LvglLock();
                Graph_Render();
                Graph_DrawLineCursor(px, py, false, 0, 0);
                Platform_LvglUnlock();
            }
        } else { /* PT-On(, PT-Off(, PT-Chg( — one pick per point */
            if (!Graph_BeginDrawing()) {
                /* no graph to draw on */
            } else if (s_draw_cursor.op == 3) {
                Graph_DrawPixel(px, py, draw_white);
            } else if (s_draw_cursor.op == 4) {
                Graph_DrawPixel(px, py, 0x0000);
            } else {
                Graph_DrawPixel(px, py, Graph_GetPixel(px, py) ? 0x0000 : draw_white);
            }
            Platform_LvglLock();
            Graph_Render();
            Graph_DrawLineCursor(px, py, false, 0, 0);
            Platform_LvglUnlock();
        }
        return true;
    }
    case TOKEN_GRAPH:
        Ui_NavTo(MODE_GRAPH_FREE_CURSOR);
        return true;
    case TOKEN_CLEAR:
        Calc_SetMode(MODE_NORMAL);
        Platform_LvglLock();
        Ui_HideAllScreens();
        Platform_LvglUnlock();
        return true;
    case TOKEN_ZOOM:
        Zoom_Reset();
        Ui_NavTo(MODE_GRAPH_ZOOM);
        return true;
    case TOKEN_Y_EQUALS:
        Ui_NavTo(MODE_GRAPH_YEQ);
        return true;
    case TOKEN_RANGE:
        Ui_NavTo(MODE_GRAPH_RANGE);
        return true;
    case TOKEN_TRACE:
        Ui_NavTo(MODE_GRAPH_TRACE);
        return true;
    case TOKEN_DRAW:
        Ui_MenuOpen(TOKEN_DRAW, MODE_GRAPH_FREE_CURSOR);
        return true;
    default:
        Calc_SetMode(MODE_NORMAL);
        Platform_LvglLock();
        Ui_HideAllScreens();
        Platform_LvglUnlock();
        return false;
    }
}
