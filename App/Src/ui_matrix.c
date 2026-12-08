/**
 * @file  ui_matrix.c
 * @brief Matrix editor UI — slot browser (MATRX tab) and cell editor (EDIT tab).
 *
 * Two sub-state machines: matrix_menu (browse/select) and matrix_edit (dimension
 * change, cell navigation, and value entry). Both run inside Matrix_HandleKey()
 * and Matrix_HandleEditKey() respectively.
 */

#include "ui_matrix.h"
#include "line_edit.h"
#include "expr_util.h"
#include "ui_menu_screen.h"
#include "ui_palette.h"
#include "ui_shared.h"
#include "calculator_core.h"
#include "calc_engine.h"
#include "calc_state.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Owns:     Matrix cell editor state (matrix_edit_cursor, matrix_edit_dim_field,
 *           LVGL cell grid) and key dispatch for matrix editor modes.
 * Not owns: CalcMatrix_t data arrays (owned by calculator_core.c / persist).
 * Locks:    All LVGL calls require Platform_LvglLock() from the caller.
 *
 * Invariant: matrix_edit_cursor ranges [-1, rows*cols-1]; -1 means cursor is
 *            on the dimension row.
 */

/*---------------------------------------------------------------------------
 * Matrix UI State
 *---------------------------------------------------------------------------*/
static lv_obj_t *ui_matrix_edit_screen = NULL;

static MenuScreen_t s_matrix_ms;

static uint8_t    matrix_edit_idx                = 0;   /* 0=[A], 1=[B], 2=[C] */
static int16_t    matrix_edit_cursor             = 0;   /* flat cell index; -1 = dim mode */
static int16_t    matrix_edit_scroll             = 0;   /* first visible cell */
static uint8_t    matrix_edit_dim_field          = 0;   /* 0=rows, 1=cols (dim mode only) */
static char       matrix_edit_buf[LE_NUMBER_BUF] = {0};
static LineEdit_t matrix_edit_value              = {matrix_edit_buf, sizeof(matrix_edit_buf), 0, 0};
static bool       matrix_edit_fresh              = false;   /* the value as loaded: typing replaces it (p. 6-4) */
static bool       matrix_edit_dirty              = false;   /* the value was changed: store it on leaving */

static lv_obj_t *matrix_edit_title_lbl = NULL;
static lv_obj_t *matrix_list_labels[7]; /* MATRIX_LIST_VISIBLE is 7 */
static lv_obj_t *matrix_edit_up_lbl   = NULL;
static lv_obj_t *matrix_edit_down_lbl = NULL;

static lv_obj_t *matrix_edit_cursor_box   = NULL;
static lv_obj_t *matrix_edit_cursor_inner = NULL;

/* Matrix dim-editor cursor column layout:
 *   col 0–1: row-label glyph ("R " / "C ")
 *   col 2–3: current value digits
 *   col 4:   cursor sits here for ROWS field
 *   col 5–6: '×' separator + next digit
 *   col 6:   cursor sits here for COLS field            */
#define MATRIX_DIM_CURSOR_ROWS_COL 4u
#define MATRIX_DIM_CURSOR_COLS_COL 6u
/* Cell value editor starts at col 4 (same layout as dim-row digit columns) */
#define MATRIX_CELL_VALUE_COL_BASE 4u

/* Strings / Constants */
static const char *const matrix_matrx_labels[6] = {
    "1:RowSwap(", "2:Row+(", "3:*Row(", "4:*Row+(", "5:det", "6:T"};
static const char *const matrix_op_insert[6] = {
    "RowSwap(", "Row+(", "*Row(", "*Row+(", "det ", "T"   /* T: postfix transpose, [A]T */
};
static const char *const matrix_edit_item_names[3] = {"[A]", "[B]", "[C]"};

/*---------------------------------------------------------------------------
 * Internal helpers
 *---------------------------------------------------------------------------*/
/* Must NOT acquire Platform_LvglLock() — called from LVGL timer; lock already held. */
void Matrix_UpdateEditCursor(void)
{
    if (matrix_edit_cursor_box == NULL) return;

    if (matrix_edit_cursor == -1) {
        uint32_t char_pos = (matrix_edit_dim_field == 0) ? MATRIX_DIM_CURSOR_ROWS_COL : MATRIX_DIM_CURSOR_COLS_COL;
        Ui_RenderCursor(matrix_edit_cursor_box, matrix_edit_cursor_inner,
                        matrix_edit_title_lbl, char_pos,
                        Calc_GetCursorVisible(), Calc_GetMode(), false);
    } else {
        int vis_idx = (int)matrix_edit_cursor - (int)matrix_edit_scroll;
        if (vis_idx < 0 || vis_idx >= 7) {
            lv_obj_add_flag(matrix_edit_cursor_box, LV_OBJ_FLAG_HIDDEN);
            return;
        }
        uint32_t char_pos = MATRIX_CELL_VALUE_COL_BASE +
                            ExprUtil_Utf8ByteToGlyph(matrix_edit_buf, matrix_edit_value.cursor);
        Ui_RenderCursor(matrix_edit_cursor_box, matrix_edit_cursor_inner,
                        matrix_list_labels[vis_idx], char_pos,
                        Calc_GetCursorVisible(), Calc_GetMode(), Calc_GetInsertMode());
    }
}

static CalcMatrix_t *matrix_edit_matrix(void) { return &CalcState_Get()->matrices[matrix_edit_idx]; }

/** Load the element under the cursor with the cursor on its first digit;
 *  on the dimensions, an empty value. */
static void matrix_edit_load_cell(void)
{
    matrix_edit_buf[0] = '\0';
    if (matrix_edit_cursor >= 0) {
        CalcMatrix_t *m = matrix_edit_matrix();
        int           r = (int)matrix_edit_cursor / (int)m->cols;
        int           c = (int)matrix_edit_cursor % (int)m->cols;
        Calc_FormatResult(CalcState_Get(), m->data[r][c], matrix_edit_buf, sizeof(matrix_edit_buf));
    }
    LineEdit_Attach(&matrix_edit_value, matrix_edit_buf, sizeof(matrix_edit_buf));
    matrix_edit_value.cursor = 0;
    matrix_edit_fresh        = true;
    matrix_edit_dirty        = false;
}

/** Store a changed element. An unchanged one is not stored again, so moving
 *  over a value doesn't round it to its displayed digits. */
static void matrix_edit_commit(void)
{
    if (matrix_edit_cursor < 0 || !matrix_edit_dirty || matrix_edit_value.len == 0) return;
    matrix_edit_dirty = false;
    CalcMatrix_t *m   = matrix_edit_matrix();
    int           r   = matrix_edit_cursor / m->cols;
    int           c   = matrix_edit_cursor % m->cols;
    m->data[r][c]     = Calc_NumberTextValue(matrix_edit_buf);
}

/*---------------------------------------------------------------------------
 * MenuScreen_t descriptor and callbacks
 *---------------------------------------------------------------------------*/

static void matrix_matrx_on_select(int idx, lv_obj_t *screen)
{
    (void)screen;
    const char *ins = matrix_op_insert[idx];
    if (ins != NULL) {
        Platform_LvglLock();
        lv_obj_add_flag(s_matrix_ms.screen, LV_OBJ_FLAG_HIDDEN);
        Platform_LvglUnlock();
        Ui_MenuInsertText(ins, &s_matrix_ms.nav.return_mode);
    }
}

static void matrix_edit_get_label(int idx, char *buf, size_t bufsz)
{
    snprintf(buf, bufsz, "%d:%s %dx%d",
             idx + 1, matrix_edit_item_names[idx],
             CalcState_Get()->matrices[idx].rows, CalcState_Get()->matrices[idx].cols);
}

static void matrix_edit_on_select(int idx, lv_obj_t *screen)
{
    (void)screen;
    matrix_edit_idx       = (uint8_t)idx;
    matrix_edit_cursor    = -1;   /* on the row dimension (p. 6-3) */
    matrix_edit_scroll    = 0;
    matrix_edit_dim_field = 0;
    matrix_edit_load_cell();
    Calc_SetMode(MODE_MATRIX_EDIT);
    Platform_LvglLock();
    lv_obj_add_flag(s_matrix_ms.screen, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(ui_matrix_edit_screen, LV_OBJ_FLAG_HIDDEN);
    Matrix_UpdateEditDisplay();
    Platform_LvglUnlock();
}

static void matrix_on_cancel(lv_obj_t *screen)
{
    (void)screen;
    Ui_MenuClose(TOKEN_MATRX);
}

static bool matrix_on_extra(Token_t t, MenuScreen_t *ms)
{
    if (t == TOKEN_MATRX) {
        Ui_MenuClose(TOKEN_MATRX);
        return true;
    }
    return MenuScreen_DefaultExtra(t, ms);
}

static const char *const matrix_tab_names[2] = {"MATRX", "EDIT"};
static const int         matrix_tab_x[2]     = {4, 100};

static const MenuTabDesc_t matrix_tabs[2] = {
    {6, matrix_matrx_labels, NULL, matrix_matrx_on_select},
    {3, NULL, matrix_edit_get_label, matrix_edit_on_select},
};

static const MenuScreenDesc_t matrix_desc = {
    .tab_count     = 2,
    .tab_names     = matrix_tab_names,
    .tab_x         = matrix_tab_x,
    .default_tab   = 0,
    .title         = NULL,
    .tabs          = matrix_tabs,
    .left_mode     = 0,
    .right_mode    = 0,
    .on_cancel     = matrix_on_cancel,
    .on_tab_switch = NULL,
    .on_extra      = matrix_on_extra,
};

/*---------------------------------------------------------------------------
 * Screen show/hide/visibility
 *---------------------------------------------------------------------------*/

/* Caller must hold Platform_LvglLock(). */
void Matrix_ShowMenuScreen(void) { lv_obj_clear_flag(s_matrix_ms.screen, LV_OBJ_FLAG_HIDDEN); }
/* Caller must hold Platform_LvglLock(). */
void Matrix_HideMenuScreen(void) { lv_obj_add_flag(s_matrix_ms.screen, LV_OBJ_FLAG_HIDDEN); }
/* Caller must hold Platform_LvglLock(). */
void Matrix_ShowEditScreen(void) { lv_obj_clear_flag(ui_matrix_edit_screen, LV_OBJ_FLAG_HIDDEN); }
/* Caller must hold Platform_LvglLock(). */
void Matrix_HideEditScreen(void) { lv_obj_add_flag(ui_matrix_edit_screen, LV_OBJ_FLAG_HIDDEN); }
/* Caller must hold Platform_LvglLock(). */
bool Matrix_IsEditScreenVisible(void)
{
    return ui_matrix_edit_screen != NULL &&
           !lv_obj_has_flag(ui_matrix_edit_screen, LV_OBJ_FLAG_HIDDEN);
}

/*---------------------------------------------------------------------------
 * UI Initialization
 *---------------------------------------------------------------------------*/
void Matrix_Init(void)
{
    lv_obj_t *scr = lv_scr_act();
    MenuScreen_Init(&s_matrix_ms, &matrix_desc, scr);

    ui_matrix_edit_screen = lv_obj_create(scr);
    lv_obj_set_size(ui_matrix_edit_screen, 320, 240); /* DISPLAY_W, DISPLAY_H */
    lv_obj_set_pos(ui_matrix_edit_screen, 0, 0);
    lv_obj_set_style_bg_color(ui_matrix_edit_screen, lv_color_hex(COLOR_BLACK), 0);
    lv_obj_set_style_border_width(ui_matrix_edit_screen, 0, 0);
    lv_obj_set_style_pad_all(ui_matrix_edit_screen, 0, 0);
    lv_obj_clear_flag(ui_matrix_edit_screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(ui_matrix_edit_screen, LV_OBJ_FLAG_HIDDEN);

    matrix_edit_title_lbl = lv_label_create(ui_matrix_edit_screen);
    lv_obj_set_pos(matrix_edit_title_lbl, 4, 4);
    lv_obj_set_style_text_font(matrix_edit_title_lbl, &jetbrains_mono_24, 0);
    lv_obj_set_style_text_color(matrix_edit_title_lbl, lv_color_hex(COLOR_WHITE), 0);
    lv_label_set_text(matrix_edit_title_lbl, "[A] 3x3");

    for (int i = 0; i < 7; i++) {
        matrix_list_labels[i] = lv_label_create(ui_matrix_edit_screen);
        lv_obj_set_pos(matrix_list_labels[i], 4, 34 + i * 30);
        lv_obj_set_style_text_font(matrix_list_labels[i], &jetbrains_mono_24, 0);
        lv_obj_set_style_text_color(matrix_list_labels[i], lv_color_hex(COLOR_WHITE), 0);
        lv_label_set_text(matrix_list_labels[i], "");
    }

    matrix_edit_down_lbl = lv_label_create(ui_matrix_edit_screen);
    lv_obj_set_pos(matrix_edit_down_lbl, 46, 34 + (7 - 1) * 30);
    lv_obj_set_style_text_font(matrix_edit_down_lbl, &jetbrains_mono_24, 0);
    lv_obj_set_style_text_color(matrix_edit_down_lbl, lv_color_hex(COLOR_AMBER), 0);
    lv_label_set_text(matrix_edit_down_lbl, "\xE2\x86\x93");
    lv_obj_add_flag(matrix_edit_down_lbl, LV_OBJ_FLAG_HIDDEN);

    matrix_edit_up_lbl = lv_label_create(ui_matrix_edit_screen);
    lv_obj_set_pos(matrix_edit_up_lbl, 46, 34);
    lv_obj_set_style_text_font(matrix_edit_up_lbl, &jetbrains_mono_24, 0);
    lv_obj_set_style_text_color(matrix_edit_up_lbl, lv_color_hex(COLOR_AMBER), 0);
    lv_label_set_text(matrix_edit_up_lbl, "\xE2\x86\x91");
    lv_obj_add_flag(matrix_edit_up_lbl, LV_OBJ_FLAG_HIDDEN);

    Ui_CreateCursorBox(ui_matrix_edit_screen, true,
                       &matrix_edit_cursor_box, &matrix_edit_cursor_inner);
}

/*---------------------------------------------------------------------------
 * Display Updates
 *---------------------------------------------------------------------------*/
/* Caller must hold Platform_LvglLock(). */
void Matrix_UpdateDisplay(void)
{
    MenuScreen_UpdateDisplay(&s_matrix_ms);
}

/* Caller must hold Platform_LvglLock(). */
void Matrix_UpdateEditDisplay(void)
{
    CalcMatrix_t *m           = &CalcState_Get()->matrices[matrix_edit_idx];
    int           total_cells = (int)m->rows * (int)m->cols;

    char title_buf[24];
    snprintf(title_buf, sizeof(title_buf), "%s %dx%d",
             matrix_edit_item_names[matrix_edit_idx], m->rows, m->cols);
    lv_obj_set_style_text_color(matrix_edit_title_lbl,
                                (matrix_edit_cursor == -1) ? lv_color_hex(COLOR_YELLOW) : lv_color_hex(COLOR_WHITE), 0);
    lv_label_set_text(matrix_edit_title_lbl, title_buf);

    lv_obj_add_flag(matrix_edit_up_lbl, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(matrix_edit_down_lbl, LV_OBJ_FLAG_HIDDEN);

    bool more_above = (matrix_edit_cursor >= 0 && matrix_edit_scroll > 0);
    bool more_below = ((int)matrix_edit_scroll + 7 < total_cells);

    for (int i = 0; i < 7; i++) {
        int cell_idx = (int)matrix_edit_scroll + i;
        if (cell_idx >= total_cells) {
            lv_label_set_text(matrix_list_labels[i], "");
            lv_obj_set_style_text_color(matrix_list_labels[i], lv_color_hex(COLOR_WHITE), 0);
            continue;
        }
        int  row_1b    = cell_idx / (int)m->cols + 1;
        int  col_1b    = cell_idx % (int)m->cols + 1;
        bool is_cursor = (matrix_edit_cursor >= 0 && cell_idx == (int)matrix_edit_cursor);
        char val_str[24];
        if (is_cursor && matrix_edit_value.len > 0) {
            snprintf(val_str, sizeof(val_str), "%s", matrix_edit_buf);
        } else {
            Calc_FormatResult(CalcState_Get(), m->data[row_1b - 1][col_1b - 1], val_str, sizeof(val_str));
        }

        bool show_down = (more_below && i == 6);
        bool show_up   = (more_above && i == 0);
        char sep       = (show_down || show_up) ? ' ' : '=';

        char row_buf[40];
        snprintf(row_buf, sizeof(row_buf), "%d,%d%c%s", row_1b, col_1b, sep, val_str);
        lv_label_set_text(matrix_list_labels[i], row_buf);
        lv_obj_set_style_text_color(matrix_list_labels[i],
                                    is_cursor ? lv_color_hex(COLOR_YELLOW) : lv_color_hex(COLOR_WHITE), 0);

        if (show_down) lv_obj_clear_flag(matrix_edit_down_lbl, LV_OBJ_FLAG_HIDDEN);
        if (show_up) lv_obj_clear_flag(matrix_edit_up_lbl, LV_OBJ_FLAG_HIDDEN);
    }

    Matrix_UpdateEditCursor();
}

/*---------------------------------------------------------------------------
 * Token Handlers
 *---------------------------------------------------------------------------*/
bool Matrix_HandleKey(Token_t t)
{
    return MenuScreen_HandleToken(&s_matrix_ms, t);
}

static const LineEditOptions_t k_cell_opt = {.text = LE_TEXT_NUMBER, .max_chars = LE_NUMBER_CHARS};

static void matrix_edit_redraw(void)
{
    Platform_LvglLock();
    Matrix_UpdateEditDisplay();
    Platform_LvglUnlock();
}

/** Back to the MATRX menu, storing a changed element first. */
/* Back to the menu: CLEAR on an empty value returns to the EDIT menu it came
 * from; the MATRX key shows the MATRX menu, as it always does ("Select
 * another screen by pressing the appropriate key, such as [MATRX]", p. 6-4). */
static void matrix_edit_to_menu(Token_t t)
{
    matrix_edit_commit();
    Calc_SetMode(MODE_MATRIX_MENU);
    Platform_LvglLock();
    if (t == TOKEN_MATRX) MenuScreen_ResetAndShow(&s_matrix_ms);
    lv_obj_add_flag(ui_matrix_edit_screen, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(s_matrix_ms.screen, LV_OBJ_FLAG_HIDDEN);
    Matrix_UpdateDisplay();
    Platform_LvglUnlock();
}

/** Store a changed element and move to element @p cell (-1: the dimensions). */
static void matrix_edit_go(int cell)
{
    matrix_edit_commit();
    matrix_edit_cursor = (int16_t)cell;
    if (cell < 0) {
        matrix_edit_dim_field = 0;
        matrix_edit_scroll    = 0;
    } else if (cell < matrix_edit_scroll) {
        matrix_edit_scroll = (int16_t)cell;
    } else if (cell >= matrix_edit_scroll + 7) {
        matrix_edit_scroll = (int16_t)(cell - 7 + 1);
    }
    matrix_edit_load_cell();
    matrix_edit_redraw();
}

/* The dimensions (p. 6-3): a digit 1-6 sets the field the cursor is on;
 * ENTER moves from the rows to the columns, then to element (1,1). */
static bool matrix_edit_dim_key(Token_t t, bool types)
{
    CalcMatrix_t *m = matrix_edit_matrix();
    switch (t) {
    case TOKEN_1 ... TOKEN_6:
        if (matrix_edit_dim_field == 0) m->rows = (uint8_t)(t - TOKEN_0);
        else m->cols = (uint8_t)(t - TOKEN_0);
        matrix_edit_redraw();
        return true;
    case TOKEN_LEFT:
    case TOKEN_RIGHT:
        matrix_edit_dim_field = (t == TOKEN_RIGHT);
        matrix_edit_redraw();
        return true;
    case TOKEN_ENTER:
        if (matrix_edit_dim_field == 0) {
            matrix_edit_dim_field = 1;
            matrix_edit_redraw();
        } else {
            matrix_edit_go(0);
        }
        return true;
    case TOKEN_DOWN:
        matrix_edit_go(0);
        return true;
    case TOKEN_CLEAR:
    case TOKEN_MATRX:
        matrix_edit_to_menu(t);
        return true;
    default:
        return types;   /* another screen's key goes on to it */
    }
}

bool Matrix_HandleEditKey(Token_t t)
{
    bool types = (t >= TOKEN_0 && t <= TOKEN_9) || t == TOKEN_DECIMAL || t == TOKEN_NEG || t == TOKEN_EE;
    if (matrix_edit_cursor < 0) return matrix_edit_dim_key(t, types);

    if (types && matrix_edit_fresh) LineEdit_Clear(&matrix_edit_value);   /* p. 6-4 */
    if (t != TOKEN_ENTER && t != TOKEN_DOWN && t != TOKEN_UP) matrix_edit_fresh = false;

    /* The value: typing a number, (-), DEL, INS, CLEAR and LEFT/RIGHT go to
     * the shared line editor. */
    LineEditResult_t r = (t == TOKEN_NEG) ? (LineEdit_ToggleSign(&matrix_edit_value) ? LE_EDITED : LE_NOCHANGE)
                                          : Calc_EditKey(&matrix_edit_value, t, &k_cell_opt);
    if (r == LE_EDITED) matrix_edit_dirty = true;
    if (r != LE_IGNORED) {
        Platform_LvglLock();
        if (r == LE_EDITED) Matrix_UpdateEditDisplay();
        else Matrix_UpdateEditCursor();
        Platform_LvglUnlock();
        return true;
    }

    CalcMatrix_t *m    = matrix_edit_matrix();
    int           last = (int)m->rows * (int)m->cols - 1;
    switch (t) {
    case TOKEN_ENTER:
    case TOKEN_DOWN:
        matrix_edit_go(matrix_edit_cursor < last ? matrix_edit_cursor + 1 : last);
        return true;
    case TOKEN_UP:
        matrix_edit_go(matrix_edit_cursor - 1);   /* from (1,1): the dimensions */
        return true;
    case TOKEN_CLEAR:   /* on an empty value: back to the menu */
    case TOKEN_MATRX:
        matrix_edit_to_menu(t);
        return true;
    default:
        if (!types) matrix_edit_commit();   /* another screen's key goes on to it */
        return types;
    }
}

/*---------------------------------------------------------------------------
 * Open / close helpers (called from Ui_MenuOpen / Ui_MenuClose in calculator_core.c)
 *---------------------------------------------------------------------------*/

/* Caller must hold Platform_LvglLock(). */
void Matrix_MenuOpen(CalcMode_t return_to)
{
    s_matrix_ms.nav.return_mode = return_to;
    Calc_SetMode(MODE_MATRIX_MENU);
    lv_obj_clear_flag(s_matrix_ms.screen, LV_OBJ_FLAG_HIDDEN);
    MenuScreen_ResetAndShow(&s_matrix_ms);
}

CalcMode_t Matrix_MenuClose(void)
{
    CalcMode_t ret              = s_matrix_ms.nav.return_mode;
    s_matrix_ms.nav.return_mode = MODE_NORMAL;
    return ret;
}
