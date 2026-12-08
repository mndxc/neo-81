/**
 * @file    ui_stat_edit.c
 * @brief   STAT DATA list editor — screen init, display update, and token handler.
 *
 * manages MODE_STAT_EDIT and the associated LVGL screen.
 * Data is accessed via Stat_GetData() / Stat_SetData() in ui_stat.c.
 *
 * Each point shows as "  n=X         =Y". The cursor is on the X or the Y
 * value (stat_edit_col) of a point, either over a digit of that value or,
 * after LEFT from its first digit, over the value's = sign (p. 7-5). The
 * value is typed through the shared line editor (line_edit.c), as a matrix
 * cell is. On the = sign INS inserts a point before this one and DEL
 * deletes it (p. 7-5).
 */

#include "ui_stat.h"
#include "calc_stat.h"
#include "calc_engine.h"
#include "expr_util.h"
#include "calculator_core.h"
#include "line_edit.h"
#include "ui_shared.h"
#include "ui_palette.h"
#include "calc_state.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define STAT_EDIT_VISIBLE 7   /* Visible rows in the DATA editor */
#define STAT_X_EQ_COL     3   /* "%3d=": the X value's = sign */
#define STAT_VALUE_WIDTH  10  /* columns the X value takes before Y's = sign */

/*---------------------------------------------------------------------------
 * Screen object — non-static so test stubs can supply a NULL definition.
 *---------------------------------------------------------------------------*/

lv_obj_t *ui_stat_edit_screen = NULL;

void Stat_ShowEditScreen(void) { lv_obj_clear_flag(ui_stat_edit_screen, LV_OBJ_FLAG_HIDDEN); }
void Stat_HideEditScreen(void) { lv_obj_add_flag(ui_stat_edit_screen, LV_OBJ_FLAG_HIDDEN); }

bool Stat_IsEditScreenVisible(void)
{
    return ui_stat_edit_screen != NULL &&
           !lv_obj_has_flag(ui_stat_edit_screen, LV_OBJ_FLAG_HIDDEN);
}

/*---------------------------------------------------------------------------
 * Editor state
 *---------------------------------------------------------------------------*/

static uint8_t    stat_edit_row    = 0;
static uint8_t    stat_edit_col    = 0;       /* 0 = X, 1 = Y */
static bool       stat_edit_on_eq  = false;   /* over the value's = sign (p. 7-5) */
static uint8_t    stat_edit_scroll = 0;
static char       stat_edit_buf[LE_NUMBER_BUF];          /* as a matrix cell's */
static LineEdit_t stat_edit_value = {stat_edit_buf, sizeof(stat_edit_buf), 0, 0};
static bool       stat_edit_fresh = false;   /* the value as loaded: typing replaces it (p. 7-5) */
static bool       stat_edit_dirty = false;   /* the value was changed: store it on leaving */

static const LineEditOptions_t k_value_opt = {.text = LE_TEXT_NUMBER, .max_chars = LE_NUMBER_CHARS};

/* LVGL objects */
static lv_obj_t *stat_edit_title_lbl = NULL;
static lv_obj_t *stat_edit_row_labels[STAT_EDIT_VISIBLE];
static lv_obj_t *stat_edit_up_lbl     = NULL;
static lv_obj_t *stat_edit_down_lbl   = NULL;
static lv_obj_t *stat_edit_cursor_box = NULL;
static lv_obj_t *stat_edit_cursor_in  = NULL;
static uint32_t  stat_edit_y_eq_col   = 0;   /* Y's = sign on the cursor's row */

/*---------------------------------------------------------------------------
 * Internal helpers
 *---------------------------------------------------------------------------*/

static void stat_fmt(double v, char *buf, size_t len)
{
    Calc_FormatResult(CalcState_Get(), v, buf, (uint8_t)(len < 255 ? len : 255));
}

/** Points shown: the data and the empty point after it (unless full). */
static uint8_t stat_edit_total(void)
{
    const StatData_t *d = Stat_GetData();
    return (d->list_len < STAT_MAX_POINTS) ? (uint8_t)(d->list_len + 1u) : STAT_MAX_POINTS;
}

/** Load the value at (row, col) with the cursor on its first digit. */
static void stat_edit_load_cell(void)
{
    const StatData_t *d = Stat_GetData();
    if (stat_edit_row < d->list_len) {
        double v = (stat_edit_col == 0) ? d->list_x[stat_edit_row] : d->list_y[stat_edit_row];
        stat_fmt(v, stat_edit_buf, sizeof(stat_edit_buf));
    } else {
        stat_edit_buf[0] = '\0';
    }
    LineEdit_Attach(&stat_edit_value, stat_edit_buf, sizeof(stat_edit_buf));
    stat_edit_value.cursor = 0;
    stat_edit_fresh        = true;
    stat_edit_dirty        = false;
}

/** Store a changed value at (row, col). A value written to the empty point
 *  after the last makes a new point. An unchanged value is not stored again,
 *  so a value isn't rounded to its displayed digits by moving over it. */
static void stat_edit_commit(void)
{
    if (!stat_edit_dirty || stat_edit_value.len == 0) return;
    stat_edit_dirty = false;

    double v = Calc_NumberTextValue(stat_edit_buf);

    StatData_t tmp;
    memcpy(&tmp, Stat_GetData(), sizeof(tmp));

    if (stat_edit_col == 0) {
        tmp.list_x[stat_edit_row] = v;
    } else {
        tmp.list_y[stat_edit_row] = v;
    }

    if (stat_edit_row >= tmp.list_len) {
        if (stat_edit_row < STAT_MAX_POINTS) {
            tmp.list_len = (uint8_t)(stat_edit_row + 1);
            /* a new point's Y is the default frequency 1 (p. 7-4) */
            if (stat_edit_col == 0) tmp.list_y[stat_edit_row] = 1.0;
            else tmp.list_x[stat_edit_row] = 0.0;
        }
    }

    Stat_SetData(&tmp);
}

/** Clamp stat_edit_scroll so the cursor row is always visible. */
static void stat_edit_fix_scroll(void)
{
    if ((int)stat_edit_row < (int)stat_edit_scroll)
        stat_edit_scroll = stat_edit_row;
    if ((int)stat_edit_row >= (int)stat_edit_scroll + STAT_EDIT_VISIBLE)
        stat_edit_scroll = (uint8_t)(stat_edit_row - STAT_EDIT_VISIBLE + 1);
}

/*---------------------------------------------------------------------------
 * Screen initialisation
 *---------------------------------------------------------------------------*/

void Stat_InitEdit(void)
{
    lv_obj_t *scr       = lv_scr_act();
    ui_stat_edit_screen = Ui_CreateScreen(scr);

    /* Title row: X and Y over the first column of their values */
    stat_edit_title_lbl = lv_label_create(ui_stat_edit_screen);
    lv_obj_set_pos(stat_edit_title_lbl, 4, 4);
    lv_obj_set_style_text_font(stat_edit_title_lbl, &jetbrains_mono_24, 0);
    lv_obj_set_style_text_color(stat_edit_title_lbl,
                                lv_color_hex(COLOR_WHITE), 0);
    lv_label_set_text(stat_edit_title_lbl, "L1  X          Y");

    /* Visible data rows */
    for (int i = 0; i < STAT_EDIT_VISIBLE; i++) {
        stat_edit_row_labels[i] = lv_label_create(ui_stat_edit_screen);
        lv_obj_set_pos(stat_edit_row_labels[i], 4, 34 + i * 30);
        lv_obj_set_style_text_font(stat_edit_row_labels[i], &jetbrains_mono_24, 0);
        lv_obj_set_style_text_color(stat_edit_row_labels[i],
                                    lv_color_hex(COLOR_WHITE), 0);
        lv_label_set_text(stat_edit_row_labels[i], "");
    }

    /* Up / down overflow arrows */
    stat_edit_up_lbl = lv_label_create(ui_stat_edit_screen);
    lv_obj_set_pos(stat_edit_up_lbl, 4, 34);
    lv_obj_set_style_text_font(stat_edit_up_lbl, &jetbrains_mono_24, 0);
    lv_obj_set_style_text_color(stat_edit_up_lbl,
                                lv_color_hex(COLOR_AMBER), 0);
    lv_label_set_text(stat_edit_up_lbl, "\xE2\x86\x91");
    lv_obj_add_flag(stat_edit_up_lbl, LV_OBJ_FLAG_HIDDEN);

    stat_edit_down_lbl = lv_label_create(ui_stat_edit_screen);
    lv_obj_set_pos(stat_edit_down_lbl, 4, 34 + (STAT_EDIT_VISIBLE - 1) * 30);
    lv_obj_set_style_text_font(stat_edit_down_lbl, &jetbrains_mono_24, 0);
    lv_obj_set_style_text_color(stat_edit_down_lbl,
                                lv_color_hex(COLOR_AMBER), 0);
    lv_label_set_text(stat_edit_down_lbl, "\xE2\x86\x93");
    lv_obj_add_flag(stat_edit_down_lbl, LV_OBJ_FLAG_HIDDEN);

    Ui_CreateCursorBox(ui_stat_edit_screen, true, &stat_edit_cursor_box, &stat_edit_cursor_in);
}

/*---------------------------------------------------------------------------
 * Display update
 *---------------------------------------------------------------------------*/

/* Caller must hold Platform_LvglLock() (or be the cursor blink timer). */
void Stat_UpdateEditCursor(void)
{
    if (stat_edit_cursor_box == NULL) return;
    int vis_idx = (int)stat_edit_row - (int)stat_edit_scroll;
    if (vis_idx < 0 || vis_idx >= STAT_EDIT_VISIBLE) {
        lv_obj_add_flag(stat_edit_cursor_box, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    uint32_t eq_col = (stat_edit_col == 0) ? STAT_X_EQ_COL : stat_edit_y_eq_col;
    uint32_t glyph  = stat_edit_on_eq ? eq_col : eq_col + 1u + ExprUtil_Utf8ByteToGlyph(stat_edit_buf, stat_edit_value.cursor);
    Ui_RenderCursor(stat_edit_cursor_box, stat_edit_cursor_in, stat_edit_row_labels[vis_idx],
                    glyph, Calc_GetCursorVisible(), Calc_GetMode(),
                    !stat_edit_on_eq && Calc_GetInsertMode());
}

void Stat_UpdateEditDisplay(void)
{
    const StatData_t *d     = Stat_GetData();
    uint8_t           total = stat_edit_total();

    bool more_above = (stat_edit_scroll > 0);
    bool more_below = ((int)stat_edit_scroll + STAT_EDIT_VISIBLE < (int)total);

    if (more_above) lv_obj_clear_flag(stat_edit_up_lbl, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(stat_edit_up_lbl, LV_OBJ_FLAG_HIDDEN);

    if (more_below) lv_obj_clear_flag(stat_edit_down_lbl, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(stat_edit_down_lbl, LV_OBJ_FLAG_HIDDEN);

    for (int i = 0; i < STAT_EDIT_VISIBLE; i++) {
        int row = (int)stat_edit_scroll + i;
        if (row >= (int)total) {
            lv_label_set_text(stat_edit_row_labels[i], "");
            lv_obj_set_style_text_color(stat_edit_row_labels[i],
                                        lv_color_hex(COLOR_WHITE), 0);
            continue;
        }

        char xbuf[24], ybuf[24];
        if (row < (int)d->list_len) {
            stat_fmt(d->list_x[row], xbuf, sizeof(xbuf));
            stat_fmt(d->list_y[row], ybuf, sizeof(ybuf));
        } else {
            xbuf[0] = '\0';
            ybuf[0] = '\0';
        }

        bool is_cursor_row = (row == (int)stat_edit_row);
        if (is_cursor_row) {   /* the value being edited, as typed */
            snprintf(stat_edit_col == 0 ? xbuf : ybuf, sizeof(xbuf), "%s", stat_edit_buf);
            size_t xlen        = ExprUtil_Utf8ByteToGlyph(xbuf, (uint32_t)strlen(xbuf));
            stat_edit_y_eq_col = STAT_X_EQ_COL + 1u + (xlen > STAT_VALUE_WIDTH ? (uint32_t)xlen : STAT_VALUE_WIDTH);
        }

        char line[60];   /* pad X by characters: a sign is 3 bytes */
        int  pad = STAT_VALUE_WIDTH + (int)strlen(xbuf) - (int)ExprUtil_Utf8ByteToGlyph(xbuf, (uint32_t)strlen(xbuf));
        snprintf(line, sizeof(line), "%3d=%-*s=%s", row + 1, pad, xbuf, ybuf);

        lv_obj_set_style_text_color(stat_edit_row_labels[i],
                                    is_cursor_row ? lv_color_hex(COLOR_YELLOW) : lv_color_hex(COLOR_WHITE), 0);
        lv_label_set_text(stat_edit_row_labels[i], line);
    }

    Stat_UpdateEditCursor();
}

/*---------------------------------------------------------------------------
 * Open (called from Stat_HandleKey DATA→Edit)
 *---------------------------------------------------------------------------*/

void Stat_EditOpen(void)
{
    stat_edit_row    = 0;
    stat_edit_col    = 0;
    stat_edit_on_eq  = false;
    stat_edit_scroll = 0;
    stat_edit_load_cell();
    Calc_SetMode(MODE_STAT_EDIT);
    Platform_LvglLock();
    Stat_HideMenuScreen();
    Stat_ShowEditScreen();
    Stat_UpdateEditDisplay();
    Platform_LvglUnlock();
}

/*---------------------------------------------------------------------------
 * Token handler helpers
 *---------------------------------------------------------------------------*/

static void stat_edit_refresh(void)
{
    Platform_LvglLock();
    Stat_UpdateEditDisplay();
    Platform_LvglUnlock();
}

/* Another point or value: scroll to it, load it, redraw. */
static void stat_edit_moved(void)
{
    stat_edit_fix_scroll();
    stat_edit_load_cell();
    stat_edit_refresh();
}

static void stat_edit_close(void)
{
    Calc_SetMode(MODE_STAT_MENU);
    Platform_LvglLock();
    Stat_HideEditScreen();
    Stat_ShowMenuScreen();
    Stat_UpdateDisplay();
    Platform_LvglUnlock();
}

/* ENTER/DOWN on a value: store it, then X → Y → next point's X. */
static void handle_stat_edit_enter_down(void)
{
    stat_edit_commit();
    if (stat_edit_col == 0) {
        stat_edit_col = 1;
    } else {
        stat_edit_col = 0;
        if ((int)stat_edit_row + 1 < (int)stat_edit_total())
            stat_edit_row++;
    }
    stat_edit_moved();
}

/* UP on a value: store it, then Y → X → previous point's Y. On the first
 * X, to the empty point after the last (p. 7-5). */
static void handle_stat_edit_up(void)
{
    stat_edit_commit();
    if (stat_edit_col == 1) {
        stat_edit_col = 0;
    } else if (stat_edit_row > 0) {
        stat_edit_row--;
        stat_edit_col = 1;
    } else {
        stat_edit_row = (uint8_t)(stat_edit_total() - 1);
    }
    stat_edit_moved();
}

/* A key over the = sign: INS, DEL, the arrows, CLEAR. A key that types
 * goes back to the value, which it replaces (p. 7-5). */
static bool handle_stat_edit_on_eq(Token_t t)
{
    switch (t) {
    case TOKEN_DEL: {
        StatData_t tmp;
        memcpy(&tmp, Stat_GetData(), sizeof(tmp));
        if (stat_edit_row < tmp.list_len) {
            CalcStat_DeleteRow(&tmp, stat_edit_row);
            Stat_SetData(&tmp);
            if (tmp.list_len > 0 && stat_edit_row >= tmp.list_len)
                stat_edit_row = (uint8_t)(tmp.list_len - 1);
            stat_edit_moved();
        }
        return true;
    }
    case TOKEN_INS: {   /* a point before this one; the cursor on its X */
        StatData_t tmp;
        memcpy(&tmp, Stat_GetData(), sizeof(tmp));
        if (CalcStat_InsertRow(&tmp, stat_edit_row)) {
            Stat_SetData(&tmp);
            stat_edit_col   = 0;
            stat_edit_on_eq = false;
            stat_edit_moved();
        }
        return true;
    }
    case TOKEN_RIGHT:   /* to the value's first digit */
        stat_edit_on_eq = false;
        stat_edit_fresh = false;
        stat_edit_refresh();
        return true;
    case TOKEN_LEFT:
        return true;
    case TOKEN_ENTER:
    case TOKEN_DOWN:
        if ((int)stat_edit_row + 1 < (int)stat_edit_total()) stat_edit_row++;
        stat_edit_moved();
        return true;
    case TOKEN_UP:
        if (stat_edit_row > 0) stat_edit_row--;
        stat_edit_moved();
        return true;
    case TOKEN_CLEAR:
        stat_edit_close();
        return true;
    default:
        return false;
    }
}

/*---------------------------------------------------------------------------
 * Token handler for MODE_STAT_EDIT
 *---------------------------------------------------------------------------*/

bool Stat_HandleEditKey(Token_t t)
{
    bool types = (t >= TOKEN_0 && t <= TOKEN_9) || t == TOKEN_DECIMAL || t == TOKEN_NEG;

    if (stat_edit_on_eq) {
        if (!types) return handle_stat_edit_on_eq(t);
        stat_edit_on_eq = false;   /* typing on the = sign replaces the value */
    }

    if (types && stat_edit_fresh) LineEdit_Clear(&stat_edit_value);   /* p. 7-5 */
    if (t != TOKEN_ENTER && t != TOKEN_DOWN && t != TOKEN_UP) stat_edit_fresh = false;

    /* The value: typing a number, (-), DEL, INS, CLEAR and LEFT/RIGHT go to
     * the shared line editor, as in a matrix cell. */
    LineEditResult_t r = (t == TOKEN_NEG) ? (LineEdit_ToggleSign(&stat_edit_value) ? LE_EDITED : LE_NOCHANGE)
                                          : Calc_EditKey(&stat_edit_value, t, &k_value_opt);
    if (r == LE_EDITED) stat_edit_dirty = true;
    if (r != LE_IGNORED) {
        Platform_LvglLock();
        if (r == LE_EDITED) Stat_UpdateEditDisplay();
        else Stat_UpdateEditCursor();
        Platform_LvglUnlock();
        return true;
    }

    switch (t) {
    case TOKEN_LEFT:   /* from the first digit onto the = sign (p. 7-5) */
        stat_edit_commit();
        stat_edit_on_eq = true;
        stat_edit_load_cell();
        stat_edit_refresh();
        return true;
    case TOKEN_ENTER:
    case TOKEN_DOWN:
        handle_stat_edit_enter_down();
        return true;
    case TOKEN_UP:
        handle_stat_edit_up();
        return true;
    case TOKEN_CLEAR:   /* on an empty value: back to the menu */
        stat_edit_close();
        return true;
    default:
        return types;
    }
}
