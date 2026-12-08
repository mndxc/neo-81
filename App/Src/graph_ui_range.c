/**
 * @file    graph_ui_range.c
 * @brief   RANGE field editor and ZOOM FACTORS editor screens.
 *
 * Part of the calculator UI super-module.
 *
 * Both editors share FieldEditor_t / field_editor_handle(), which types
 * through the shared line editor (line_edit.h).
 *
 * All LVGL calls must be made under Platform_LvglLock()/Platform_LvglUnlock() except from
 * cursor_timer_cb (which runs inside lv_task_handler — mutex already held).
 */

#include "graph_ui_range.h"
#include "ui_shared.h"
#include "expr_util.h"
#include "calculator_core.h"
#include "calc_engine.h"
#include "calc_state.h"
#include "graph.h"
#include "line_edit.h"
#include "ui_graph_zoom.h"  /* Zoom_Reset(), Zoom_ShowScreen(), Zoom_UpdateDisplay() */
#include "ui_palette.h"
#include "lvgl.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/*---------------------------------------------------------------------------
 * Private types
 *---------------------------------------------------------------------------*/

typedef struct {
    uint8_t field;     /* 0=Xmin 1=Xmax 2=Xscl 3=Ymin 4=Ymax 5=Yscl 6=Xres */
    char    buf[LE_NUMBER_BUF];   /* In-progress edit buffer */
    uint8_t len;       /* Current length of buf */
    uint8_t cursor;    /* Insertion point within buf */
} RangeEditorState_t;

typedef struct {
    double  x_fact, y_fact;    /* XFact / YFact zoom multipliers (persisted) */
    uint8_t field;             /* 0=XFact, 1=YFact */
    char    buf[LE_NUMBER_BUF];           /* In-progress edit buffer */
    uint8_t len;
    uint8_t cursor;
} ZoomFactorsState_t;

/* A screen of numeric fields edited in place (RANGE, ZOOM FACTORS). */
typedef struct {
    char    *buf;
    uint8_t  cap;                /* sizeof(buf) */
    uint8_t *len;
    uint8_t *cursor;
    uint8_t *field;              /* the field being edited */
    uint8_t (*last_field)(void);
    void (*load)(void);        /* buf <- the field's value */
    void (*commit)(void);      /* the field's value <- buf, if valid */
    void (*update)(void);      /* refresh display labels */
    void (*highlight)(void);   /* mark the current field */
    void (*cursor_fn)(void);   /* reposition cursor widget */
} FieldEditor_t;

/*---------------------------------------------------------------------------
 * Constants
 *---------------------------------------------------------------------------*/

#define RANGE_ROW_COUNT_FUNC  7
#define RANGE_ROW_COUNT_PARAM 9

static const char *const zoom_factors_names[2] = {"XFact=", "YFact="};

static const char *const range_field_names_func[RANGE_ROW_COUNT_FUNC] = {
    "Xmin=", "Xmax=", "Xscl=", "Ymin=", "Ymax=", "Yscl=", "Xres="};
static const char *const range_field_names_param[RANGE_ROW_COUNT_PARAM] = {
    "Tmin=", "Tmax=", "Tstep=", "Xmin=", "Xmax=", "Xscl=", "Ymin=", "Ymax=", "Yscl="};
/* Alias pointing to the active name set — updated when param_mode changes */
static const char *const *range_field_names = range_field_names_func;

/*---------------------------------------------------------------------------
 * LVGL object pointers
 *---------------------------------------------------------------------------*/

/* Screen pointers — private; accessed externally via Graph_*RangeScreen() / Graph_*ZoomFactorsScreen() */
static lv_obj_t *ui_graph_range_screen        = NULL;
static lv_obj_t *ui_graph_zoom_factors_screen = NULL;

/* RANGE editor labels and cursor — 9 rows max (7 func, 9 param) */
static lv_obj_t *ui_lbl_range_rows[RANGE_ROW_COUNT_PARAM];
static lv_obj_t *range_cursor_box   = NULL;
static lv_obj_t *range_cursor_inner = NULL;

/* ZOOM FACTORS labels and cursor */
static lv_obj_t *ui_lbl_zoom_factors_rows[2];
static lv_obj_t *zoom_factors_cursor_box   = NULL;
static lv_obj_t *zoom_factors_cursor_inner = NULL;

/*---------------------------------------------------------------------------
 * State instances
 *---------------------------------------------------------------------------*/

static RangeEditorState_t s_range = {0};
static ZoomFactorsState_t s_zf    = {.x_fact = 4.0, .y_fact = 4.0};

/* The field being edited, on whichever screen is open (p. 3-6, 3-15). */
static bool s_field_fresh = false;   /* as loaded: typing replaces it */
static bool s_field_dirty = false;   /* changed: store it on leaving the field */

/* A value as the screen shows it: 10 digits, as on the Home screen. */
static void field_format(double v, char *buf, size_t len)
{
    Calc_FormatResult(CalcState_Get(), v, buf, (uint8_t)(len < 255 ? len : 255));
}

/* The field's text was loaded into the edit buffer, the cursor on its first digit. */
static void field_loaded(void)
{
    s_field_fresh = true;
    s_field_dirty = false;
}

/* The edited value, if it was changed: then it is no longer changed. A
 * value moved over is not stored again, so it isn't rounded to its digits
 * on the screen. False for an unchanged or empty field. */
static bool field_take(const char *buf, uint8_t len, double *val)
{
    if (!s_field_dirty || len == 0) return false;
    s_field_dirty = false;
    *val          = Calc_NumberTextValue(buf);
    return true;
}

/*---------------------------------------------------------------------------
 * Forward declarations
 *---------------------------------------------------------------------------*/

static double range_field_value(uint8_t field);
static void   zoom_factors_reset(void);
static void   zoom_factors_load_field(void);
static void   zoom_factors_update_highlight(void);

/*---------------------------------------------------------------------------
 * Screen show/hide/visibility
 *---------------------------------------------------------------------------*/

void Graph_ShowRangeScreen(void) { lv_obj_clear_flag(ui_graph_range_screen, LV_OBJ_FLAG_HIDDEN); }
void Graph_HideRangeScreen(void) { lv_obj_add_flag(ui_graph_range_screen, LV_OBJ_FLAG_HIDDEN); }
bool Graph_IsRangeScreenVisible(void)
{
    return ui_graph_range_screen != NULL &&
           !lv_obj_has_flag(ui_graph_range_screen, LV_OBJ_FLAG_HIDDEN);
}
void Graph_ShowZoomFactorsScreen(void) { lv_obj_clear_flag(ui_graph_zoom_factors_screen, LV_OBJ_FLAG_HIDDEN); }
void Graph_HideZoomFactorsScreen(void) { lv_obj_add_flag(ui_graph_zoom_factors_screen, LV_OBJ_FLAG_HIDDEN); }
bool Graph_IsZoomFactorsScreenVisible(void)
{
    return ui_graph_zoom_factors_screen != NULL &&
           !lv_obj_has_flag(ui_graph_zoom_factors_screen, LV_OBJ_FLAG_HIDDEN);
}

/*---------------------------------------------------------------------------
 * Initialisation helpers
 *---------------------------------------------------------------------------*/

static void ui_init_range_screen(lv_obj_t *parent)
{
    ui_graph_range_screen = lv_obj_create(parent);
    lv_obj_set_size(ui_graph_range_screen, DISPLAY_W, DISPLAY_H);
    lv_obj_set_pos(ui_graph_range_screen, 0, 0);
    lv_obj_set_style_bg_color(ui_graph_range_screen,
                              lv_color_hex(COLOR_BLACK), 0);
    lv_obj_set_style_border_width(ui_graph_range_screen, 0, 0);
    lv_obj_set_style_pad_all(ui_graph_range_screen, 0, 0);
    lv_obj_clear_flag(ui_graph_range_screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(ui_graph_range_screen, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *lbl_range_title = lv_label_create(ui_graph_range_screen);
    lv_obj_set_pos(lbl_range_title, 4, 4);
    lv_obj_set_style_text_font(lbl_range_title, &jetbrains_mono_24, 0);
    lv_obj_set_style_text_color(lbl_range_title,
                                lv_color_hex(COLOR_WHITE), 0);
    lv_label_set_text(lbl_range_title, "RANGE");

    for (int i = 0; i < RANGE_ROW_COUNT_PARAM; i++) {
        ui_lbl_range_rows[i] = lv_label_create(ui_graph_range_screen);
        lv_obj_set_pos(ui_lbl_range_rows[i], 4, 30 + i * 30);
        lv_obj_set_style_text_font(ui_lbl_range_rows[i], &jetbrains_mono_24, 0);
        lv_obj_set_style_text_color(ui_lbl_range_rows[i],
                                    lv_color_hex(COLOR_WHITE), 0);
        /* Rows 7-8 start off hidden (only visible in parametric mode) */
        if (i >= RANGE_ROW_COUNT_FUNC)
            lv_obj_add_flag(ui_lbl_range_rows[i], LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(ui_lbl_range_rows[i],
                          (i < RANGE_ROW_COUNT_FUNC) ? range_field_names_func[i] : "");
    }

    Ui_CreateCursorBox(ui_graph_range_screen, true, &range_cursor_box, &range_cursor_inner);
}

static void ui_init_zoom_factors_screen(lv_obj_t *parent)
{
    ui_graph_zoom_factors_screen = lv_obj_create(parent);
    lv_obj_set_size(ui_graph_zoom_factors_screen, DISPLAY_W, DISPLAY_H);
    lv_obj_set_pos(ui_graph_zoom_factors_screen, 0, 0);
    lv_obj_set_style_bg_color(ui_graph_zoom_factors_screen, lv_color_hex(COLOR_BLACK), 0);
    lv_obj_set_style_border_width(ui_graph_zoom_factors_screen, 0, 0);
    lv_obj_set_style_pad_all(ui_graph_zoom_factors_screen, 0, 0);
    lv_obj_clear_flag(ui_graph_zoom_factors_screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(ui_graph_zoom_factors_screen, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *lbl_zf_title = lv_label_create(ui_graph_zoom_factors_screen);
    lv_obj_set_pos(lbl_zf_title, 4, 4);
    lv_obj_set_style_text_font(lbl_zf_title, &jetbrains_mono_24, 0);
    lv_obj_set_style_text_color(lbl_zf_title, lv_color_hex(COLOR_WHITE), 0);
    lv_label_set_text(lbl_zf_title, "ZOOM FACTORS");

    for (int i = 0; i < 2; i++) {
        ui_lbl_zoom_factors_rows[i] = lv_label_create(ui_graph_zoom_factors_screen);
        lv_obj_set_pos(ui_lbl_zoom_factors_rows[i], 4, 30 + i * 30);
        lv_obj_set_style_text_font(ui_lbl_zoom_factors_rows[i], &jetbrains_mono_24, 0);
        lv_obj_set_style_text_color(ui_lbl_zoom_factors_rows[i], lv_color_hex(COLOR_WHITE), 0);
        lv_label_set_text(ui_lbl_zoom_factors_rows[i], zoom_factors_names[i]);
    }

    Ui_CreateCursorBox(ui_graph_zoom_factors_screen, true,
                       &zoom_factors_cursor_box, &zoom_factors_cursor_inner);
}

void Range_Init(lv_obj_t *parent)
{
    ui_init_range_screen(parent);
    ui_init_zoom_factors_screen(parent);
}

/*---------------------------------------------------------------------------
 * RANGE state helpers
 *---------------------------------------------------------------------------*/

static uint8_t range_field_max(void)
{
    return Graph_GetState()->param_mode ? (RANGE_ROW_COUNT_PARAM - 1) : (RANGE_ROW_COUNT_FUNC - 1);
}

static void range_sync_names(void)
{
    /* Update the alias and show/hide extra rows to match current mode */
    bool param         = Graph_GetState()->param_mode;
    range_field_names  = param ? range_field_names_param : range_field_names_func;
    uint8_t show_count = param ? RANGE_ROW_COUNT_PARAM : RANGE_ROW_COUNT_FUNC;
    for (int i = 0; i < RANGE_ROW_COUNT_PARAM; i++) {
        if (ui_lbl_range_rows[i] == NULL) continue;
        if (i < show_count)
            lv_obj_clear_flag(ui_lbl_range_rows[i], LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(ui_lbl_range_rows[i], LV_OBJ_FLAG_HIDDEN);
    }
}

static void range_field_reset(void)
{
    s_range.field  = 0;
    s_range.len    = 0;
    s_range.buf[0] = '\0';
    s_range.cursor = 0;
}

static double range_field_value(uint8_t field)
{
    const GraphState_t *gs = Graph_GetState();
    if (gs->param_mode) {
        switch (field) {
        case 0: return gs->t_min;
        case 1: return gs->t_max;
        case 2: return gs->t_step;
        case 3: return gs->x_min;
        case 4: return gs->x_max;
        case 5: return gs->x_scl;
        case 6: return gs->y_min;
        case 7: return gs->y_max;
        case 8: return gs->y_scl;
        }
    } else {
        double vals[RANGE_ROW_COUNT_FUNC] = {
            gs->x_min, gs->x_max, gs->x_scl,
            gs->y_min, gs->y_max, gs->y_scl,
            gs->x_res};
        if (field < RANGE_ROW_COUNT_FUNC) return vals[field];
    }
    return 0.0;
}

static void range_load_field(void)
{
    field_format(range_field_value(s_range.field), s_range.buf, sizeof(s_range.buf));
    s_range.len    = (uint8_t)strlen(s_range.buf);
    s_range.cursor = 0;
    field_loaded();
}

static void range_commit_field(void)
{
    double val;
    if (!field_take(s_range.buf, s_range.len, &val)) return;
    const GraphState_t *gs = Graph_GetState();
    if (gs->param_mode) {
        /* Xscl or Yscl 0 turns tick marks off (p. 3-6); Tstep must be > 0 */
        switch (s_range.field) {
        case 0: Graph_SetParamWindow(val, gs->t_max, gs->t_step); break;
        case 1: Graph_SetParamWindow(gs->t_min, val, gs->t_step); break;
        case 2:
            if (val > 0.0) Graph_SetParamWindow(gs->t_min, gs->t_max, val);
            break;
        case 3: Graph_SetWindow(val, gs->x_max, gs->y_min, gs->y_max, gs->x_scl, gs->y_scl, gs->x_res); break;
        case 4: Graph_SetWindow(gs->x_min, val, gs->y_min, gs->y_max, gs->x_scl, gs->y_scl, gs->x_res); break;
        case 5:
            if (val >= 0.0) Graph_SetWindow(gs->x_min, gs->x_max, gs->y_min, gs->y_max, val, gs->y_scl, gs->x_res);
            break;
        case 6: Graph_SetWindow(gs->x_min, gs->x_max, val, gs->y_max, gs->x_scl, gs->y_scl, gs->x_res); break;
        case 7: Graph_SetWindow(gs->x_min, gs->x_max, gs->y_min, val, gs->x_scl, gs->y_scl, gs->x_res); break;
        case 8:
            if (val >= 0.0) Graph_SetWindow(gs->x_min, gs->x_max, gs->y_min, gs->y_max, gs->x_scl, val, gs->x_res);
            break;
        }
    } else {
        switch (s_range.field) {
        case 0: Graph_SetWindow(val, gs->x_max, gs->y_min, gs->y_max, gs->x_scl, gs->y_scl, gs->x_res); break;
        case 1: Graph_SetWindow(gs->x_min, val, gs->y_min, gs->y_max, gs->x_scl, gs->y_scl, gs->x_res); break;
        case 2:
            if (val >= 0.0) Graph_SetWindow(gs->x_min, gs->x_max, gs->y_min, gs->y_max, val, gs->y_scl, gs->x_res);
            break;
        case 3: Graph_SetWindow(gs->x_min, gs->x_max, val, gs->y_max, gs->x_scl, gs->y_scl, gs->x_res); break;
        case 4: Graph_SetWindow(gs->x_min, gs->x_max, gs->y_min, val, gs->x_scl, gs->y_scl, gs->x_res); break;
        case 5:
            if (val >= 0.0) Graph_SetWindow(gs->x_min, gs->x_max, gs->y_min, gs->y_max, gs->x_scl, val, gs->x_res);
            break;
        case 6: {
            int32_t iv = (int32_t)val;
            if (iv >= 1 && iv <= 8) Graph_SetWindow(gs->x_min, gs->x_max, gs->y_min, gs->y_max, gs->x_scl, gs->y_scl, (double)iv);
        } break;
        }
    }
}

static void range_update_highlight(void)
{
    uint8_t count = Graph_GetState()->param_mode ? RANGE_ROW_COUNT_PARAM : RANGE_ROW_COUNT_FUNC;
    for (uint8_t i = 0; i < count; i++) {
        lv_obj_t *lbl = ui_lbl_range_rows[i];
        if (lbl == NULL) continue;
        lv_obj_set_style_text_color(lbl,
                                    (i == s_range.field) ? lv_color_hex(COLOR_YELLOW)
                                                         : lv_color_hex(COLOR_WHITE),
                                    0);
    }
}

/*---------------------------------------------------------------------------
 * RANGE display and cursor
 *---------------------------------------------------------------------------*/

void Range_UpdateDisplay(void)
{
    uint8_t count = Graph_GetState()->param_mode ? RANGE_ROW_COUNT_PARAM : RANGE_ROW_COUNT_FUNC;
    char    row_buf[40];
    char    val_buf[24];
    for (int i = 0; i < count; i++) {
        if (ui_lbl_range_rows[i] == NULL) continue;
        if (i == (int)s_range.field && s_range.len > 0) {
            snprintf(row_buf, sizeof(row_buf), "%s%s",
                     range_field_names[i], s_range.buf);
        } else {
            field_format(range_field_value((uint8_t)i), val_buf, sizeof(val_buf));
            snprintf(row_buf, sizeof(row_buf), "%s%s",
                     range_field_names[i], val_buf);
        }
        lv_label_set_text(ui_lbl_range_rows[i], row_buf);
    }
}

void Range_UpdateCursor(void)
{
    if (range_cursor_box == NULL || ui_lbl_range_rows[s_range.field] == NULL) return;
    uint32_t char_pos = (uint32_t)strlen(range_field_names[s_range.field]) +
                        ExprUtil_Utf8ByteToGlyph(s_range.buf, s_range.cursor);
    Ui_RenderCursor(range_cursor_box, range_cursor_inner,
                    ui_lbl_range_rows[s_range.field], char_pos,
                    Calc_GetCursorVisible(), Calc_GetMode(), Calc_GetInsertMode());
}

/*---------------------------------------------------------------------------
 * Nav entry point
 *---------------------------------------------------------------------------*/

void Range_Enter(void)
{
    range_sync_names();
    range_field_reset();
    range_load_field();
    lv_obj_clear_flag(ui_graph_range_screen, LV_OBJ_FLAG_HIDDEN);
    Range_UpdateDisplay();
    range_update_highlight();
    Range_UpdateCursor();
}

/*---------------------------------------------------------------------------
 * ZOOM FACTORS state helpers
 *---------------------------------------------------------------------------*/

static void zoom_factors_reset(void)
{
    s_zf.field  = 0;
    s_zf.len    = 0;
    s_zf.buf[0] = '\0';
    s_zf.cursor = 0;
}

static void zoom_factors_load_field(void)
{
    double val = (s_zf.field == 0) ? s_zf.x_fact : s_zf.y_fact;
    field_format(val, s_zf.buf, sizeof(s_zf.buf));
    s_zf.len    = (uint8_t)strlen(s_zf.buf);
    s_zf.cursor = 0;
    field_loaded();
}

static void zoom_factors_commit_field(void)
{
    double val;
    if (!field_take(s_zf.buf, s_zf.len, &val) || val < 1.0) return;
    if (s_zf.field == 0) s_zf.x_fact = val;
    else s_zf.y_fact = val;
}

static void zoom_factors_update_highlight(void)
{
    for (int i = 0; i < 2; i++) {
        if (ui_lbl_zoom_factors_rows[i] == NULL) continue;
        lv_obj_set_style_text_color(ui_lbl_zoom_factors_rows[i],
                                    (i == (int)s_zf.field) ? lv_color_hex(COLOR_YELLOW)
                                                           : lv_color_hex(COLOR_WHITE),
                                    0);
    }
}

/*---------------------------------------------------------------------------
 * ZOOM FACTORS display and cursor
 *---------------------------------------------------------------------------*/

void ZoomFactors_UpdateDisplay(void)
{
    char   buf[40];
    double vals[2] = {s_zf.x_fact, s_zf.y_fact};
    for (int i = 0; i < 2; i++) {
        if (ui_lbl_zoom_factors_rows[i] == NULL) continue;
        if (i == (int)s_zf.field && s_zf.len > 0) {
            snprintf(buf, sizeof(buf), "%s%s", zoom_factors_names[i], s_zf.buf);
        } else {
            char val_str[24];
            field_format(vals[i], val_str, sizeof(val_str));
            snprintf(buf, sizeof(buf), "%s%s", zoom_factors_names[i], val_str);
        }
        lv_label_set_text(ui_lbl_zoom_factors_rows[i], buf);
    }
}

void ZoomFactors_UpdateCursor(void)
{
    if (zoom_factors_cursor_box == NULL) return;
    if (ui_lbl_zoom_factors_rows[s_zf.field] == NULL) return;
    uint32_t char_pos = (uint32_t)strlen(zoom_factors_names[s_zf.field]) +
                        ExprUtil_Utf8ByteToGlyph(s_zf.buf, s_zf.cursor);
    Ui_RenderCursor(zoom_factors_cursor_box, zoom_factors_cursor_inner,
                    ui_lbl_zoom_factors_rows[s_zf.field], char_pos,
                    Calc_GetCursorVisible(), Calc_GetMode(), Calc_GetInsertMode());
}

/*---------------------------------------------------------------------------
 * Nav entry point
 *---------------------------------------------------------------------------*/

void ZoomFactors_Enter(void)
{
    zoom_factors_reset();
    zoom_factors_load_field();
    lv_obj_clear_flag(ui_graph_zoom_factors_screen, LV_OBJ_FLAG_HIDDEN);
    ZoomFactors_UpdateDisplay();
    zoom_factors_update_highlight();
    ZoomFactors_UpdateCursor();
}

/*---------------------------------------------------------------------------
 * Persist accessors
 *---------------------------------------------------------------------------*/

double ZoomFactors_GetX(void) { return s_zf.x_fact; }
double ZoomFactors_GetY(void) { return s_zf.y_fact; }

void ZoomFactors_Set(double x_fact, double y_fact)
{
    s_zf.x_fact = x_fact;
    s_zf.y_fact = y_fact;
}

/*---------------------------------------------------------------------------
 * Shared field-editor helper
 * Used by Range_HandleKey and ZoomFactors_HandleKey.
 *---------------------------------------------------------------------------*/

/* Keys common to both field editors: UP, DOWN and ENTER keep the value and
 * move to another field; typing a number, DEL, INS, CLEAR and LEFT/RIGHT go
 * to the shared line editor. Acquires Platform_LvglLock() when the screen
 * changes. False for any other key, and for CLEAR on an empty field (the
 * screen leaves). */
static bool field_editor_handle(Token_t t, const FieldEditor_t *fe)
{
    static const LineEditOptions_t opt = {.text = LE_TEXT_NUMBER, .max_chars = LE_NUMBER_CHARS};
    if (t == TOKEN_UP || t == TOKEN_DOWN || t == TOKEN_ENTER) {
        fe->commit();
        if (t == TOKEN_UP ? *fe->field > 0 : *fe->field < fe->last_field())
            *fe->field = (uint8_t)(*fe->field + (t == TOKEN_UP ? -1 : 1));
        fe->load();
        Platform_LvglLock();
        fe->update();
        fe->highlight();
        fe->cursor_fn();
        Platform_LvglUnlock();
        return true;
    }
    LineEdit_t le    = {fe->buf, fe->cap, *fe->len, *fe->cursor};
    bool       types = (t >= TOKEN_0 && t <= TOKEN_9) || t == TOKEN_DECIMAL || t == TOKEN_NEG || t == TOKEN_EE;
    if (types && s_field_fresh) LineEdit_Clear(&le);   /* p. 3-6, 3-15 */
    s_field_fresh      = false;
    LineEditResult_t r = Calc_EditKey(&le, t, &opt);
    *fe->len           = le.len;
    *fe->cursor        = le.cursor;
    if (r == LE_EDITED) s_field_dirty = true;
    if (r == LE_IGNORED) return t == TOKEN_LEFT;   /* LEFT at the start: nothing */
    Platform_LvglLock();
    if (r == LE_EDITED) fe->update();
    fe->cursor_fn();
    Platform_LvglUnlock();
    return true;
}

/*---------------------------------------------------------------------------
 * Token handlers
 *---------------------------------------------------------------------------*/

static uint8_t range_last_field(void) { return range_field_max(); }

static const FieldEditor_t k_range_editor = {
    .buf        = s_range.buf,
    .cap        = sizeof(s_range.buf),
    .len        = &s_range.len,
    .cursor     = &s_range.cursor,
    .field      = &s_range.field,
    .last_field = range_last_field,
    .load       = range_load_field,
    .commit     = range_commit_field,
    .update     = Range_UpdateDisplay,
    .highlight  = range_update_highlight,
    .cursor_fn  = Range_UpdateCursor,
};

bool Range_HandleKey(Token_t t)
{
    if (field_editor_handle(t, &k_range_editor)) return true;

    switch (t) {
    case TOKEN_NEG: {                   /* (-) toggles the sign; the cursor goes to the end */
        LineEdit_t le = {s_range.buf, sizeof(s_range.buf), s_range.len, s_range.cursor};
        if (LineEdit_ToggleSign(&le)) s_field_dirty = true;
        s_range.len    = le.len;
        s_range.cursor = le.len;
        Platform_LvglLock();
        Range_UpdateDisplay();
        Range_UpdateCursor();
        Platform_LvglUnlock();
        return true;
    }

    case TOKEN_GRAPH:   /* Xmin >= Xmax is ERROR 11, as from any key that graphs */
        range_commit_field();
        Ui_NavTo(MODE_GRAPH_FREE_CURSOR);
        return true;
    case TOKEN_RANGE:
    case TOKEN_CLEAR:                   /* CLEAR on an empty field: leave */
        Calc_SetMode(MODE_NORMAL);
        range_field_reset();
        Platform_LvglLock();
        Ui_HideAllScreens();
        Range_UpdateDisplay();
        Platform_LvglUnlock();
        return true;

    case TOKEN_MATRX:
    case TOKEN_STAT:   /* on to the matrix or data edit screens (p. 1-25), from Home */
        range_commit_field();
        range_field_reset();
        Calc_SetMode(MODE_NORMAL);
        Ui_MenuOpen(t, MODE_NORMAL);   /* hides this screen */
        return true;

    case TOKEN_ZOOM:
    case TOKEN_Y_EQUALS:
    case TOKEN_TRACE:
        range_commit_field();
        if (t == TOKEN_ZOOM) Zoom_Reset();
        Ui_NavTo(t == TOKEN_ZOOM                ? MODE_GRAPH_ZOOM
                 : t == TOKEN_TRACE             ? MODE_GRAPH_TRACE
                 : Graph_GetState()->param_mode ? MODE_GRAPH_PARAM_YEQ
                                                : MODE_GRAPH_YEQ);
        return true;

    default:
        Platform_LvglLock();
        Ui_UpdateStatusBar();
        Range_UpdateCursor();
        Platform_LvglUnlock();
        return true;
    }
}

static uint8_t zoom_factors_last_field(void) { return 1; }

static const FieldEditor_t k_zoom_factors_editor = {
    .buf        = s_zf.buf,
    .cap        = sizeof(s_zf.buf),
    .len        = &s_zf.len,
    .cursor     = &s_zf.cursor,
    .field      = &s_zf.field,
    .last_field = zoom_factors_last_field,
    .load       = zoom_factors_load_field,
    .commit     = zoom_factors_commit_field,
    .update     = ZoomFactors_UpdateDisplay,
    .highlight  = zoom_factors_update_highlight,
    .cursor_fn  = ZoomFactors_UpdateCursor,
};

bool ZoomFactors_HandleKey(Token_t t)
{
    if (field_editor_handle(t, &k_zoom_factors_editor)) return true;

    switch (t) {
    case TOKEN_ZOOM:
    case TOKEN_CLEAR:                   /* CLEAR on an empty field: back to ZOOM */
        if (t == TOKEN_ZOOM) zoom_factors_commit_field();
        zoom_factors_reset();
        Zoom_Reset();
        Calc_SetMode(MODE_GRAPH_ZOOM);
        Platform_LvglLock();
        Ui_HideAllScreens();
        Zoom_ShowScreen();
        Zoom_UpdateDisplay();
        Platform_LvglUnlock();
        return true;

    case TOKEN_MATRX:
    case TOKEN_STAT:   /* on to the matrix or data edit screens (p. 1-25), from Home */
        zoom_factors_commit_field();
        zoom_factors_reset();
        Calc_SetMode(MODE_NORMAL);
        Ui_MenuOpen(t, MODE_NORMAL);   /* hides this screen */
        return true;

    case TOKEN_Y_EQUALS:
    case TOKEN_RANGE:
    case TOKEN_GRAPH:
    case TOKEN_TRACE:
        zoom_factors_commit_field();
        zoom_factors_reset();
        Ui_NavTo(t == TOKEN_RANGE               ? MODE_GRAPH_RANGE
                 : t == TOKEN_GRAPH             ? MODE_GRAPH_FREE_CURSOR
                 : t == TOKEN_TRACE             ? MODE_GRAPH_TRACE
                 : Graph_GetState()->param_mode ? MODE_GRAPH_PARAM_YEQ
                                                : MODE_GRAPH_YEQ);
        return true;

    default:
        Platform_LvglLock();
        ZoomFactors_UpdateCursor();
        Platform_LvglUnlock();
        return true;
    }
}
