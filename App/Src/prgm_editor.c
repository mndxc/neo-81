/**
 * @file    prgm_editor.c
 * @brief   Program line editor — LVGL screen, cursor, and token handler.
 *
 * Owns all editor LVGL objects, the working
 * line buffer, and the editor token handler.  Cross-module coordination
 * (navigate-up-to-new-name, return-to-menu) uses registered callbacks so
 * this module does not include ui_prgm.h, keeping the dependency graph
 * acyclic.
 *
 * Dependency summary:
 *   prgm_editor.c → prgm_editor.h, prgm_exec.h, ui_shared.h, ui_palette.h,
 *                   calculator_core.h, ui_prgm_ctl.h, ui_prgm_io.h,
 *                   ui_prgm_exec.h, ui_prgm_mode.h
 *   ui_prgm.c     → prgm_editor.h   (one-way; no cycle)
 */
#include "prgm_editor.h"
#include "prgm_exec.h"
#include "line_edit.h"
#include "calc_store.h"   /* CALC_STORE_ARROW */
#include "expr_util.h"   /* ExprUtil_Utf8ByteToGlyph */
#include "ui_shared.h"
#include "ui_palette.h"
#include "calculator_core.h"
#include "ui_prgm_ctl.h"
#include "ui_prgm_io.h"
#include "ui_prgm_exec.h"
#include "ui_prgm_mode.h"
#include <stdio.h>
#include <string.h>

/* Geometry constants shared with ui_prgm.c */
#define PRGM_EDITOR_VISIBLE 7   /* visible editor rows */

/*===========================================================================
 * Editor state — all private to this module
 *===========================================================================*/

static lv_obj_t *s_editor_screen = NULL;
static lv_obj_t *s_title_lbl     = NULL;
static lv_obj_t *s_line_labels[PRGM_EDITOR_VISIBLE];
static lv_obj_t *s_scroll_up    = NULL;
static lv_obj_t *s_scroll_down  = NULL;
static lv_obj_t *s_cursor_box   = NULL;
static lv_obj_t *s_cursor_inner = NULL;

static uint8_t s_edit_idx       = 0;   /* slot being edited */
static uint8_t s_edit_line      = 0;   /* current line (0-based) */
static uint8_t s_edit_scroll    = 0;   /* first visible line */
static uint8_t s_edit_col       = 0;   /* cursor byte-offset in current line */
static uint8_t s_edit_num_lines = 0;   /* total lines in active program */
static bool    s_from_new       = false; /* editor opened from new-name screen */

/* Working line buffer — plain .bss */
static char s_edit_lines[PRGM_MAX_LINES][PRGM_MAX_LINE_LEN];

/* Cross-module callbacks set by ui_prgm.c */
static void (*s_nav_up_cb)(void)         = NULL;
static void (*s_return_to_menu_cb)(void) = NULL;

/*===========================================================================
 * Private helpers
 *===========================================================================*/

/* The program's size as saved: its lines and the newlines between them. */
static size_t body_len(void)
{
    size_t n = s_edit_num_lines > 0 ? s_edit_num_lines - 1u : 0u;
    for (int i = 0; i < (int)s_edit_num_lines; i++)
        n += strlen(s_edit_lines[i]);
    return n;
}

/* True while the program fits its store (PRGM_BODY_LEN with the NUL). The
 * editor refuses an edit that would break this, so saving drops nothing. */
static bool body_fits(void) { return body_len() < PRGM_BODY_LEN; }

/* Reassembles s_edit_lines and writes to the FLASH store. */
static void flatten_to_store_internal(void)
{
    char   body[PRGM_BODY_LEN];
    size_t off = 0;
    for (int i = 0; i < (int)s_edit_num_lines; i++) {
        size_t len = strlen(s_edit_lines[i]);
        if (off + len + 1 > PRGM_BODY_LEN) break;   /* can't happen: body_fits() */
        memcpy(body + off, s_edit_lines[i], len);
        off += len;
        if (i < (int)s_edit_num_lines - 1 && off + 1 < PRGM_BODY_LEN)
            body[off++] = '\n';
    }
    body[off] = '\0';
    Prgm_SetBody(s_edit_idx, body);
}

/* Returns true if the current line already has a Lbl/Goto label char (B4). */
static bool prgm_label_full(void)
{
    const char *line = s_edit_lines[s_edit_line];
    return (strncmp(line, "Lbl ", 4) == 0 && strlen(line) > 4) ||
           (strncmp(line, "Goto ", 5) == 0 && strlen(line) > 5);
}

/* Adjusts scroll so s_edit_line is within the visible window. */
static void scroll_to_line(void)
{
    if ((int)s_edit_line < (int)s_edit_scroll)
        s_edit_scroll = s_edit_line;
    else if ((int)s_edit_line >= (int)s_edit_scroll + PRGM_EDITOR_VISIBLE)
        s_edit_scroll = (uint8_t)(s_edit_line - PRGM_EDITOR_VISIBLE + 1);
}

/* Redraws all editor labels, scroll indicators, and cursor.
 * Must be called under Platform_LvglLock(). */
static void update_display_locked(void)
{
    char id[3];
    Prgm_SlotId(s_edit_idx, id);
    char        title[20];
    const char *ename = Prgm_GetName(s_edit_idx);
    if (ename[0] != '\0')
        snprintf(title, sizeof(title), "Prgm%s  %s", id, ename);
    else
        snprintf(title, sizeof(title), "Prgm%s", id);
    lv_label_set_text(s_title_lbl, title);

    for (int i = 0; i < PRGM_EDITOR_VISIBLE; i++) {
        int line = (int)s_edit_scroll + i;
        if (line < (int)s_edit_num_lines) {
            char buf[PRGM_MAX_LINE_LEN + 2];
            snprintf(buf, sizeof(buf), ":%s", s_edit_lines[line]);
            lv_label_set_text(s_line_labels[i], buf);
            lv_obj_set_style_text_color(s_line_labels[i],
                                        lv_color_hex(line == (int)s_edit_line ? COLOR_YELLOW : COLOR_WHITE), 0);
        } else {
            lv_label_set_text(s_line_labels[i], "");
        }
    }

    if (s_edit_scroll > 0)
        lv_obj_clear_flag(s_scroll_up, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(s_scroll_up, LV_OBJ_FLAG_HIDDEN);
    if ((int)(s_edit_scroll + PRGM_EDITOR_VISIBLE) < (int)s_edit_num_lines)
        lv_obj_clear_flag(s_scroll_down, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(s_scroll_down, LV_OBJ_FLAG_HIDDEN);

    PrgmEditor_CursorUpdate();
}

/* The line being edited, as a view for the shared line editor. */
static LineEdit_t edit_line(void)
{
    LineEdit_t le;
    LineEdit_Attach(&le, s_edit_lines[s_edit_line], PRGM_MAX_LINE_LEN);
    if (s_edit_col < le.len) le.cursor = s_edit_col;
    return le;
}

/* After the line's text changed: save the program, redraw. */
static void line_changed(void)
{
    flatten_to_store_internal();
    Platform_LvglLock();
    update_display_locked();
    Platform_LvglUnlock();
}

/* Typing, DEL, INS, CLEAR and LEFT/RIGHT: the shared line editor. X|T
 * types X; STO types the store arrow →, which the executor reads; a Lbl
 * or Goto takes a one-character name. False for keys it leaves to the
 * editor: LEFT at the start, CLEAR on an empty line, keys that type nothing. */
static bool editor_edit(Token_t t)
{
    static const LineEditOptions_t opt = {.text = LE_TEXT_ANY, .x_t = "X"};
    if (prgm_label_full() && ((t >= TOKEN_0 && t <= TOKEN_9) || (t >= TOKEN_A && t <= TOKEN_Z)))
        return true;
    char before[PRGM_MAX_LINE_LEN];
    memcpy(before, s_edit_lines[s_edit_line], sizeof before);
    LineEdit_t       le = edit_line();
    LineEditResult_t r  = (t == TOKEN_STO) ? (LineEdit_Insert(&le, CALC_STORE_ARROW) ? LE_EDITED : LE_NOCHANGE)
                                           : Calc_EditKey(&le, t, &opt);
    if (t == TOKEN_STO && r == LE_EDITED) {   /* a variable's letter follows: alpha (p. 1-20) */
        Calc_SetReturnMode(MODE_PRGM_EDITOR);
        Calc_SetMode(MODE_ALPHA);
    }
    if (r == LE_EDITED && !body_fits()) {   /* the program is full */
        memcpy(s_edit_lines[s_edit_line], before, sizeof before);
        return true;
    }
    s_edit_col = le.cursor;
    if (r == LE_EDITED) {
        line_changed();
    } else if (r != LE_IGNORED) {
        Platform_LvglLock();
        PrgmEditor_CursorUpdate();
        Platform_LvglUnlock();
    }
    return r != LE_IGNORED;
}

/*===========================================================================
 * Navigation, deletion, insertion sub-handlers
 *===========================================================================*/

static void editor_insert_line(void);

static void editor_handle_nav(Token_t t)
{
    switch (t) {
    case TOKEN_UP:
        if (s_edit_line > 0) {
            s_edit_line--;
            s_edit_col = 0;
            scroll_to_line();
            Platform_LvglLock();
            update_display_locked();
            Platform_LvglUnlock();
        } else if (s_edit_col == 0 && s_from_new) {
            /* back up to the name-entry title */
            flatten_to_store_internal();
            Calc_SetMode(MODE_ALPHA_LOCK);
            Calc_SetReturnMode(MODE_PRGM_NEW_NAME);
            Platform_LvglLock();
            lv_obj_add_flag(s_editor_screen, LV_OBJ_FLAG_HIDDEN);
            Platform_LvglUnlock();
            s_from_new = false;
            if (s_nav_up_cb) s_nav_up_cb();
        }
        break;
    case TOKEN_DOWN:
    case TOKEN_ENTER:
        if (t == TOKEN_ENTER && Calc_GetInsertMode()) {
            editor_insert_line();
            return;
        }
        if (s_edit_line + 1 < s_edit_num_lines) {
            s_edit_line++;
        } else if (s_edit_num_lines < PRGM_MAX_LINES && body_len() + 1u < PRGM_BODY_LEN) {
            s_edit_lines[s_edit_num_lines][0] = '\0';
            s_edit_num_lines++;
            s_edit_line++;
            flatten_to_store_internal();
        }
        s_edit_col = 0;
        scroll_to_line();
        Platform_LvglLock();
        update_display_locked();
        Platform_LvglUnlock();
        break;
    default: break;
    }
}

/* INS ENTER (p. 8-6): a blank command below this one, from its end, or
 * above it, from its start; the cursor goes to the blank line. */
static void editor_insert_line(void)
{
    if (s_edit_num_lines >= PRGM_MAX_LINES || body_len() + 1u >= PRGM_BODY_LEN) return;
    uint8_t at = (s_edit_col == 0) ? s_edit_line : (uint8_t)(s_edit_line + 1u);
    for (int i = (int)s_edit_num_lines; i > (int)at; i--)
        memcpy(s_edit_lines[i], s_edit_lines[i - 1], PRGM_MAX_LINE_LEN);
    s_edit_lines[at][0] = '\0';
    s_edit_num_lines++;
    s_edit_line = at;
    s_edit_col  = 0;
    scroll_to_line();
    line_changed();
}

/* 2nd ENTRY (p. 8-5): the Home screen's last entry becomes this command,
 * as it becomes the Home line. */
static void editor_entry(void)
{
    const char *last = Calc_LastEntry();
    if (last == NULL || strlen(last) >= PRGM_MAX_LINE_LEN) return;
    char before[PRGM_MAX_LINE_LEN];
    memcpy(before, s_edit_lines[s_edit_line], sizeof before);
    snprintf(s_edit_lines[s_edit_line], PRGM_MAX_LINE_LEN, "%s", last);
    if (!body_fits()) {   /* the program is full */
        memcpy(s_edit_lines[s_edit_line], before, sizeof before);
        return;
    }
    s_edit_col = (uint8_t)strlen(s_edit_lines[s_edit_line]);
    line_changed();
}

/* DEL on an empty line removes the line (when it isn't the only one). */
static bool editor_delete_line(void)
{
    if (s_edit_lines[s_edit_line][0] != '\0' || s_edit_num_lines <= 1) return false;
    for (int i = (int)s_edit_line; i < (int)s_edit_num_lines - 1; i++)
        memcpy(s_edit_lines[i], s_edit_lines[i + 1], PRGM_MAX_LINE_LEN);
    s_edit_num_lines--;
    if (s_edit_line > 0) s_edit_line--;
    s_edit_col = (uint8_t)strlen(s_edit_lines[s_edit_line]);
    scroll_to_line();
    line_changed();
    return true;
}

/* CLEAR on an empty line: back to the PRGM menu when it is the only line. */
static void editor_clear_empty_line(void)
{
    if (s_edit_num_lines != 1) return;
    Calc_SetMode(MODE_PRGM_MENU);
    Platform_LvglLock();
    lv_obj_add_flag(s_editor_screen, LV_OBJ_FLAG_HIDDEN);
    Platform_LvglUnlock();
    if (s_return_to_menu_cb) s_return_to_menu_cb();
}


/*===========================================================================
 * Public API
 *===========================================================================*/

void PrgmEditor_InitScreen(lv_obj_t *parent_scr)
{
    s_editor_screen = Ui_CreateScreen(parent_scr);

    s_title_lbl = lv_label_create(s_editor_screen);
    lv_obj_set_pos(s_title_lbl, 4, 4);
    lv_obj_set_style_text_font(s_title_lbl, &jetbrains_mono_24, 0);
    lv_obj_set_style_text_color(s_title_lbl, lv_color_hex(COLOR_YELLOW), 0);
    lv_label_set_text(s_title_lbl, "PRGM");

    for (int i = 0; i < PRGM_EDITOR_VISIBLE; i++) {
        s_line_labels[i] = lv_label_create(s_editor_screen);
        lv_obj_set_pos(s_line_labels[i], 4, 30 + i * 30);
        lv_obj_set_style_text_font(s_line_labels[i], &jetbrains_mono_24, 0);
        lv_obj_set_style_text_color(s_line_labels[i], lv_color_hex(COLOR_WHITE), 0);
        lv_label_set_text(s_line_labels[i], "");
    }

    /* Editor lines are ":<content>" with ':' at X=4.
     * Indicators sit at X=4 with opaque bg to replace the colon visually. */
    s_scroll_down = lv_label_create(s_editor_screen);
    lv_obj_set_pos(s_scroll_down, 4, 30 + (PRGM_EDITOR_VISIBLE - 1) * 30);
    lv_obj_set_style_text_font(s_scroll_down, &jetbrains_mono_24, 0);
    lv_obj_set_style_text_color(s_scroll_down, lv_color_hex(COLOR_AMBER), 0);
    lv_obj_set_style_bg_color(s_scroll_down, lv_color_hex(COLOR_BLACK), 0);
    lv_obj_set_style_bg_opa(s_scroll_down, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(s_scroll_down, 0, 0);
    lv_label_set_text(s_scroll_down, "\xE2\x86\x93");
    lv_obj_add_flag(s_scroll_down, LV_OBJ_FLAG_HIDDEN);

    s_scroll_up = lv_label_create(s_editor_screen);
    lv_obj_set_pos(s_scroll_up, 4, 30);
    lv_obj_set_style_text_font(s_scroll_up, &jetbrains_mono_24, 0);
    lv_obj_set_style_text_color(s_scroll_up, lv_color_hex(COLOR_AMBER), 0);
    lv_obj_set_style_bg_color(s_scroll_up, lv_color_hex(COLOR_BLACK), 0);
    lv_obj_set_style_bg_opa(s_scroll_up, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(s_scroll_up, 0, 0);
    lv_label_set_text(s_scroll_up, "\xE2\x86\x91");
    lv_obj_add_flag(s_scroll_up, LV_OBJ_FLAG_HIDDEN);

    Ui_CreateCursorBox(s_editor_screen, true, &s_cursor_box, &s_cursor_inner);
}

void PrgmEditor_OpenAt(uint8_t slot, uint16_t line, uint16_t col)
{
    PrgmEditor_Open(slot, false);
    if (s_edit_num_lines == 0) return;
    s_edit_line = (uint8_t)(line < s_edit_num_lines ? line : s_edit_num_lines - 1u);
    size_t len  = strlen(s_edit_lines[s_edit_line]);
    s_edit_col  = (uint8_t)(col < len ? col : len);
    scroll_to_line();
    Platform_LvglLock();
    update_display_locked();
    Platform_LvglUnlock();
}

void PrgmEditor_Open(uint8_t slot, bool from_new)
{
    s_edit_idx       = slot;
    s_edit_line      = 0;
    s_edit_scroll    = 0;
    s_edit_col       = 0;
    s_from_new       = from_new;
    s_edit_num_lines = Prgm_SplitLines(Prgm_GetBody(slot), s_edit_lines);
    Calc_SetInsertMode(false);  /* the editor always opens in overwrite mode */
    Calc_SetMode(MODE_PRGM_EDITOR);
    Platform_LvglLock();
    lv_obj_clear_flag(s_editor_screen, LV_OBJ_FLAG_HIDDEN);
    update_display_locked();
    Platform_LvglUnlock();
}

bool PrgmEditor_HandleToken(Token_t t)
{
    if (t == TOKEN_DEL && editor_delete_line()) return true;
    if (editor_edit(t)) return true;
    switch (t) {
    case TOKEN_UP:
    case TOKEN_DOWN:
    case TOKEN_ENTER:
        editor_handle_nav(t);
        return true;
    case TOKEN_CLEAR:
        editor_clear_empty_line();
        return true;
    case TOKEN_ENTRY:
        editor_entry();
        return true;
    case TOKEN_Y_EQUALS:   /* another screen's key leaves the editor (p. 8-5) */
    case TOKEN_RANGE:
    case TOKEN_ZOOM:
    case TOKEN_TRACE:
    case TOKEN_GRAPH:
        flatten_to_store_internal();
        Calc_SetMode(MODE_NORMAL);
        Platform_LvglLock();
        lv_obj_add_flag(s_editor_screen, LV_OBJ_FLAG_HIDDEN);
        Platform_LvglUnlock();
        return false;   /* the key goes on to the Home screen's handler */
    case TOKEN_TEST:
        Ui_MenuOpen(TOKEN_TEST, MODE_PRGM_EDITOR);
        return true;
    case TOKEN_MATH:
        Ui_MenuOpen(TOKEN_MATH, MODE_PRGM_EDITOR);
        return true;
    case TOKEN_PRGM:
        Calc_SetMode(MODE_PRGM_CTL_MENU);
        Platform_LvglLock();
        lv_obj_add_flag(s_editor_screen, LV_OBJ_FLAG_HIDDEN);
        PrgmCtl_Show();
        Platform_LvglUnlock();
        return true;
    case TOKEN_MODE:
        Calc_SetMode(MODE_PRGM_MODE_NUMBER);
        Platform_LvglLock();
        lv_obj_add_flag(s_editor_screen, LV_OBJ_FLAG_HIDDEN);
        PrgmMode_ShowNumber();
        Platform_LvglUnlock();
        return true;
    case TOKEN_VARS:
        Ui_MenuOpen(TOKEN_VARS, MODE_PRGM_EDITOR);
        return true;
    case TOKEN_MATRX:
        Ui_MenuOpen(TOKEN_MATRX, MODE_PRGM_EDITOR);
        return true;
    case TOKEN_Y_VARS:
        Ui_MenuOpen(TOKEN_Y_VARS, MODE_PRGM_EDITOR);
        return true;
    case TOKEN_STAT:
        Ui_MenuOpen(TOKEN_STAT, MODE_PRGM_EDITOR);
        return true;
    case TOKEN_DRAW:
        Ui_MenuOpen(TOKEN_DRAW, MODE_PRGM_EDITOR);
        return true;
    default:
        return true;
    }
}

void PrgmEditor_InsertStr(const char *s)
{
    if (!s || !*s) return;
    char before[PRGM_MAX_LINE_LEN];
    memcpy(before, s_edit_lines[s_edit_line], sizeof before);
    LineEdit_t le = edit_line();
    LineEdit_Insert(&le, s);
    if (!body_fits()) {   /* the program is full */
        memcpy(s_edit_lines[s_edit_line], before, sizeof before);
        return;
    }
    s_edit_col = le.cursor;
}

void PrgmEditor_FlattenToStore(void)
{
    flatten_to_store_internal();
}

void PrgmEditor_RefreshDisplay(void)
{
    Platform_LvglLock();
    update_display_locked();
    Platform_LvglUnlock();
}

void PrgmEditor_CursorUpdate(void)
{
    if (s_cursor_box == NULL) return;
    int vis = (int)s_edit_line - (int)s_edit_scroll;
    if (vis < 0 || vis >= PRGM_EDITOR_VISIBLE) {
        lv_obj_add_flag(s_cursor_box, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    /* the cursor's glyph, +1 for the ":" the label starts with */
    uint32_t glyph = ExprUtil_Utf8ByteToGlyph(s_edit_lines[s_edit_line], s_edit_col) + 1;
    Ui_RenderCursor(s_cursor_box, s_cursor_inner, s_line_labels[vis], glyph,
                    Calc_GetCursorVisible(), Calc_GetMode(), Calc_GetInsertMode());
}

void PrgmEditor_MenuInsert(const char *s)
{
    PrgmEditor_InsertStr(s);
    flatten_to_store_internal();
    Platform_LvglLock();
    lv_obj_clear_flag(s_editor_screen, LV_OBJ_FLAG_HIDDEN);
    update_display_locked();
    Platform_LvglUnlock();
    Calc_SetMode(MODE_PRGM_EDITOR);
}

lv_obj_t *PrgmEditor_GetScreen(void)
{
    return s_editor_screen;
}

uint8_t PrgmEditor_GetSlot(void)
{
    return s_edit_idx;
}

void PrgmEditor_SetNavUpCallback(void (*cb)(void))
{
    s_nav_up_cb = cb;
}

void PrgmEditor_SetReturnToMenuCallback(void (*cb)(void))
{
    s_return_to_menu_cb = cb;
}
