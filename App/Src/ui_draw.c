/**
 * @file    ui_draw.c
 * @brief   DRAW menu UI (2nd+PRGM).
 *
 * Single-list menu, 7 items, no tabs:
 *   1:ClrDraw  — inserts "ClrDraw" (p. 5-4); from the graph it clears at once
 *   2:Line(    — inserts "Line(" into expression buffer
 *   3:PT-On(   — inserts "PT-On("
 *   4:PT-Off(  — inserts "PT-Off("
 *   5:PT-Chg(  — inserts "PT-Chg("
 *   6:DrawF    — inserts "DrawF "
 *   7:Shade(   — inserts "Shade("
 *
 * Items 2–7 return the user to the expression editor (or Y= editor if opened
 * from there) to complete the argument list before pressing ENTER.
 *
 * Drawings go into the graph itself (graph_draw.h): they stay until ClrDraw
 * or until "Smart Graph" replots (guidebook p. 5-3).
 */

#include "ui_draw.h"
#include "ui_menu_screen.h"
#include "graph_ui.h"
#include "ui_shared.h"
#include "calculator_core.h"
#include "calc_engine.h"
#include "graph.h"
#include "graph_draw.h"
#include "ui_palette.h"
#include "calc_state.h"
#include <string.h>

/*---------------------------------------------------------------------------
 * Constants
 *---------------------------------------------------------------------------*/

#define DRAW_ITEM_COUNT 7

static const char *const draw_item_names[DRAW_ITEM_COUNT] = {
    "1:ClrDraw",
    "2:Line(",
    "3:PT-On(",
    "4:PT-Off(",
    "5:PT-Chg(",
    "6:DrawF",
    "7:Shade(",
};

/* Text each item inserts into the line being edited. */
static const char *const draw_item_insert[DRAW_ITEM_COUNT] = {
    "ClrDraw",
    "Line(",
    "PT-On(",
    "PT-Off(",
    "PT-Chg(",
    "DrawF ",
    "Shade(",
};

/*---------------------------------------------------------------------------
 * Helpers
 *---------------------------------------------------------------------------*/

/* Returns true when the DRAW menu was opened from an on-graph mode, meaning
 * the user wants interactive cursor-pick rather than expression-buffer insertion. */
static bool is_graph_context(CalcMode_t m)
{
    return m == MODE_GRAPH_FREE_CURSOR || m == MODE_GRAPH_TRACE || m == MODE_GRAPH_ZBOX || m == MODE_GRAPH_ZOOM_CURSOR || m == MODE_GRAPH_DRAW_CURSOR;
}

/* ClrDraw (p. 5-4): the drawings are gone; a graph on the screen is shown
 * again without them. */
static void clr_draw(void)
{
    Graph_ClearDrawings();
    if (Graph_IsVisible()) {
        Platform_LvglLock();
        Graph_Render();
        Platform_LvglUnlock();
    }
}

/* The other DRAW instructions also display the graph (p. 5-3). */
static void show_graph(void)
{
    Platform_LvglLock();
    Ui_HideAllScreens();
    Graph_SetVisible(true);
    Graph_Render();
    Platform_LvglUnlock();
}

/*---------------------------------------------------------------------------
 * MenuScreen_t descriptor and callbacks
 *---------------------------------------------------------------------------*/

static MenuScreen_t s_ms;

/* Back to the screen where you were (p. 1-18). A graph is shown again as
 * GRAPH or TRACE shows it: closing the menu alone left the graph's mode
 * with the graph hidden. */
static void draw_close(void)
{
    CalcMode_t back = Ui_MenuClose(TOKEN_DRAW);
    if (is_graph_context(back)) Ui_NavTo(back);
    else Ui_UpdateCalculatorDisplay();
}

static void draw_on_select(int idx, lv_obj_t *screen)
{
    (void)screen;

    /* ClrDraw from a graph: the drawings go at once, there is no line to
     * copy it to. Elsewhere it is copied like the others (p. 5-4). */
    if (idx == 0 && is_graph_context(s_ms.nav.return_mode)) {
        Graph_ClearDrawings();
        draw_close();
        return;
    }

    /* Items 2–5 (Line(, PT-On(, PT-Off(, PT-Chg(): enter interactive cursor-pick
     * when the menu was opened from a graph canvas mode (guidebook p. 5-2/5-5/5-6). */
    if (idx <= 4 && is_graph_context(s_ms.nav.return_mode)) {
        Draw_EnterCursorPick((uint8_t)(idx + 1));
        return;
    }

    /* All other cases: insert token text and return to the calling editor. */
    Platform_LvglLock();
    lv_obj_add_flag(s_ms.screen, LV_OBJ_FLAG_HIDDEN);
    Platform_LvglUnlock();
    Ui_MenuInsertText(draw_item_insert[idx], &s_ms.nav.return_mode);
}

static void draw_on_cancel(lv_obj_t *screen)
{
    (void)screen;
    draw_close();
}

static const MenuTabDesc_t s_tab = {
    DRAW_ITEM_COUNT, draw_item_names, NULL, draw_on_select};

static const MenuScreenDesc_t s_desc = {
    .tab_count     = 0,
    .tab_names     = NULL,
    .tab_x         = NULL,
    .default_tab   = 0,
    .title         = "DRAW",
    .tabs          = &s_tab,
    .left_mode     = 0,
    .right_mode    = 0,
    .on_cancel     = draw_on_cancel,
    .on_tab_switch = NULL,
    .on_extra      = MenuScreen_DefaultExtra,
};

/*---------------------------------------------------------------------------
 * Screen show/hide
 *---------------------------------------------------------------------------*/

void Draw_HideScreen(void) { lv_obj_add_flag(s_ms.screen, LV_OBJ_FLAG_HIDDEN); }

/*---------------------------------------------------------------------------
 * UI Initialization
 *---------------------------------------------------------------------------*/

void Draw_Init(void)
{
    MenuScreen_Init(&s_ms, &s_desc, lv_scr_act());
}

/*---------------------------------------------------------------------------
 * Token Handler
 *---------------------------------------------------------------------------*/

bool Draw_HandleKey(Token_t t)
{
    return MenuScreen_HandleToken(&s_ms, t);
}

/*---------------------------------------------------------------------------
 * Open / close helpers (called from Ui_MenuOpen / Ui_MenuClose in calculator_core.c)
 *---------------------------------------------------------------------------*/

void Draw_MenuOpen(CalcMode_t return_to)
{
    s_ms.nav.return_mode = return_to;
    Calc_SetMode(MODE_DRAW_MENU);
    lv_obj_clear_flag(s_ms.screen, LV_OBJ_FLAG_HIDDEN);
    MenuScreen_ResetAndShow(&s_ms);
}

CalcMode_t Draw_MenuClose(void)
{
    CalcMode_t ret       = s_ms.nav.return_mode;
    s_ms.nav.return_mode = MODE_NORMAL;
    return ret;
}

/*---------------------------------------------------------------------------
 * DRAW instructions from the Home screen or a program (p. 5-2 to 5-9)
 *
 * An instruction runs in three steps, each of which can fail with the
 * TI-81's error (p. B-4): its arguments are split and evaluated, the graph
 * is brought up to date, then the instruction draws. Nothing is drawn and
 * the graph isn't shown unless all three succeed.
 *---------------------------------------------------------------------------*/

#define DRAW_WHITE      0xFFFFu
#define DRAW_SHADE_GREY 0x8410u   /* mid-grey 50 % */
#define DRAW_MAX_ARGS   6         /* one more than Shade('s five, to catch a sixth */

/* One argument: the text [start, end), surrounding spaces trimmed. */
typedef struct {
    const char *start, *end;
} DrawArg_t;

/* An instruction's arguments, and the value of each one that is a number. */
typedef struct {
    DrawArg_t arg[DRAW_MAX_ARGS];
    double    val[DRAW_MAX_ARGS];
    uint8_t   count;
} DrawCall_t;

typedef struct {
    const char *name;                         /* up to and including its '(' */
    uint8_t     min_args, max_args;
    uint8_t     first_number;                 /* arguments before it are functions of X */
    CalcError_t (*run)(const DrawCall_t *c);  /* draws; the graph is up to date */
} DrawInstr_t;

static DrawArg_t trimmed(const char *start, const char *end)
{
    while (start < end && *start == ' ')
        start++;
    while (end > start && end[-1] == ' ')
        end--;
    return (DrawArg_t){start, end};
}

/* Split the arguments that follow an instruction's '(' at top-level commas,
 * into c. The closing ')' may be left off at the end of the line, as in any
 * expression; anything after it, or a seventh argument, is ERROR 06. */
static CalcError_t split_args(const char *p, DrawCall_t *c)
{
    c->count = 0;
    for (;;) {
        const char *start = p;
        uint8_t     depth = 0;
        for (; *p != '\0' && !(depth == 0 && (*p == ',' || *p == ')')); p++) {
            if (*p == '(') depth++;
            else if (*p == ')') depth--;
        }
        if (c->count == DRAW_MAX_ARGS) return CALC_ERR_SYNTAX;
        c->arg[c->count++] = trimmed(start, p);
        if (*p != ',') break;
        p++;
    }
    if (*p == ')') p++;
    return (*p == '\0') ? CALC_OK : CALC_ERR_SYNTAX;
}

/* Copy an argument's text to out (MAX_EXPR_LEN + 1 bytes); an empty one is ERROR 06. */
static CalcError_t arg_text(DrawArg_t a, char *out)
{
    size_t len = (size_t)(a.end - a.start);
    if (len == 0 || len > MAX_EXPR_LEN) return CALC_ERR_SYNTAX;
    memcpy(out, a.start, len);
    out[len] = '\0';
    return CALC_OK;
}

/* Evaluate an argument that must be a number: its own error if it fails,
 * ERROR 05 if it is a matrix (as storing one to a number is). */
static CalcError_t eval_arg(DrawArg_t a, double *out)
{
    char        buf[MAX_EXPR_LEN + 1];
    CalcError_t err = arg_text(a, buf);
    if (err != CALC_OK) return err;
    CalcResult_t r = Calc_Evaluate(CalcState_Get(), buf);
    if (r.error != CALC_OK) return r.error;
    if (r.has_matrix) return CALC_ERR_MATRIX_OP;
    *out = r.value;
    return CALC_OK;
}

/* Split and evaluate @p args (after the '(') for @p in. */
static CalcError_t read_args(const DrawInstr_t *in, const char *args, DrawCall_t *c)
{
    CalcError_t err = split_args(args, c);
    if (err != CALC_OK) return err;
    if (c->count < in->min_args || c->count > in->max_args) return CALC_ERR_SYNTAX;
    for (uint8_t i = in->first_number; i < c->count && err == CALC_OK; i++)
        err = eval_arg(c->arg[i], &c->val[i]);
    return err;
}

/* Bring the graph up to date for drawing on it (p. 5-3): the error that
 * stops it, ERROR 11 RANGE or a selected function's, is the instruction's. */
static CalcError_t begin_drawing(void)
{
    if (Graph_BeginDrawing()) return CALC_OK;
    GraphPlotError_t e;
    return Graph_TakePlotError(&e) ? e.err : CALC_ERR_RANGE;
}

static CalcError_t run_line(const DrawCall_t *c)
{
    Graph_DrawLineAt(c->val[0], c->val[1], c->val[2], c->val[3], DRAW_WHITE);
    return CALC_OK;
}

static CalcError_t run_pt_on(const DrawCall_t *c)
{
    Graph_DrawPointAt(c->val[0], c->val[1], DRAW_WHITE);
    return CALC_OK;
}

static CalcError_t run_pt_off(const DrawCall_t *c)
{
    Graph_DrawPointAt(c->val[0], c->val[1], 0x0000);
    return CALC_OK;
}

static CalcError_t run_pt_chg(const DrawCall_t *c)
{
    Graph_TogglePointAt(c->val[0], c->val[1], DRAW_WHITE);
    return CALC_OK;
}

/* Shade(lower, upper [, resolution, Xbeg, Xend]) (p. 5-8): the last three
 * default to Xres, Xmin and Xmax. The resolution is an integer from 1 to 8,
 * as Xres is: anything else is ERROR 16 INVALID (p. B-6). */
static CalcError_t run_shade(const DrawCall_t *c)
{
    const GraphState_t *gs  = Graph_GetState();
    double              res = c->count > 2 ? c->val[2] : gs->x_res;
    double              beg = c->count > 3 ? c->val[3] : gs->x_min;
    double              end = c->count > 4 ? c->val[4] : gs->x_max;
    if (res != (int)res || res < 1 || res > 8) return CALC_ERR_INVALID;

    char        lower[MAX_EXPR_LEN + 1], upper[MAX_EXPR_LEN + 1];
    CalcError_t err = arg_text(c->arg[0], lower);
    if (err == CALC_OK) err = arg_text(c->arg[1], upper);
    if (err != CALC_OK) return err;
    return Graph_Shade(lower, upper, (int)res, beg, end, DRAW_SHADE_GREY);
}

static const DrawInstr_t k_instrs[] = {
    {"Line(", 4, 4, 0, run_line},
    {"PT-On(", 2, 2, 0, run_pt_on},
    {"PT-Off(", 2, 2, 0, run_pt_off},
    {"PT-Chg(", 2, 2, 0, run_pt_chg},
    {"Shade(", 2, 5, 2, run_shade},
};

static CalcError_t run_instr(const DrawInstr_t *in, const char *args)
{
    DrawCall_t  c;
    CalcError_t err = read_args(in, args, &c);
    if (err == CALC_OK) err = begin_drawing();
    if (err == CALC_OK) err = in->run(&c);
    if (err == CALC_OK) show_graph();
    return err;
}

/* DrawF function (p. 5-7): no parentheses, the rest of the line is the function. */
static CalcError_t run_drawf(const char *expr)
{
    char        buf[MAX_EXPR_LEN + 1];
    CalcError_t err = arg_text(trimmed(expr, expr + strlen(expr)), buf);
    if (err == CALC_OK) err = begin_drawing();
    if (err == CALC_OK) err = Graph_DrawF(buf, DRAW_WHITE);
    if (err == CALC_OK) show_graph();
    return err;
}

bool Draw_TryExecute(const char *line, CalcError_t *err)
{
    *err = CALC_OK;
    if (strcmp(line, "ClrDraw") == 0) {
        clr_draw();
        return true;
    }
    if (strncmp(line, "DrawF ", 6) == 0) {
        *err = run_drawf(line + 6);
        return true;
    }
    for (size_t i = 0; i < sizeof k_instrs / sizeof k_instrs[0]; i++) {
        size_t n = strlen(k_instrs[i].name);
        if (strncmp(line, k_instrs[i].name, n) == 0) {
            *err = run_instr(&k_instrs[i], line + n);
            return true;
        }
    }
    return false;
}
