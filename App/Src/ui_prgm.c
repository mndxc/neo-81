/**
 * @file ui_prgm.c
 * @brief Program (PRGM) slot browser, new-name entry, and output adapter.
 *
 * Owns the EXEC/EDIT/ERASE tab browser (37 slots), the new-program name-entry
 * screen, the runtime Menu( overlay, and the PrgmOutput_t hardware adapter.
 * The line editor is now in prgm_editor.c.
 *
 * Supported CTL commands: If (single-line), Goto, Lbl, IS>(, DS<(, Stop, prgm (subroutine).
 * Supported I/O commands: Disp, Input, ClrHome, Pause, DispHome, DispGraph.
 * Removed per TI-81 spec: Then/Else/While/For/Return/Prompt/Output(/Menu(.
 * Remaining: hardware validation (P10). Command reference: docs/PRGM_COMMANDS.md
 */
#include "ui_prgm.h"
#include "ui_error.h"
#include "prgm_editor.h"
#include "ui_prgm_ctl.h"
#include "ui_prgm_io.h"
#include "ui_prgm_exec.h"
#include "ui_prgm_mode.h"
#include "ui_palette.h"
#include "ui_shared.h"
#include "calculator_core.h"
#include "expr_editor.h"
#include "calc_history.h"
#include "expr_util.h"
#include "ui_input.h"
#include "prgm_exec.h"
#include "calc_engine.h"
#include "graph.h"
#include "graph_ui_cursor.h"
#include "ui_menu_screen.h"
#include "calc_state.h"
#include "platform.h"
#include <stdio.h>
#include <string.h>

/*
 * Owns:     PRGM menu screens (s_prgm_ms, s_prgm_edit_ms), the name-entry
 *           editor, and key dispatch for MODE_PRGM_*.
 * Not owns: Program FLASH storage or execution (owned by prgm_exec.c).
 * Locks:    All LVGL calls require Platform_LvglLock() from the caller.
 */

/* PRGM menu/editor geometry */
#define PRGM_TAB_COUNT 3   /* EXEC, EDIT, NEW */
/* PRGM_MAX_LINES and PRGM_MAX_LINE_LEN are defined in prgm_exec.h (via ui_prgm.h) */

/* PRGM menu state — owned by MenuScreen_t */
static MenuScreen_t s_prgm_ms;

/* PRGM NEW name entry state */
lv_obj_t        *ui_prgm_new_screen                    = NULL;
static char      prgm_new_name[PRGM_NAME_BYTE_LEN + 1] = {0};
static uint8_t   prgm_new_name_len                     = 0;
static uint8_t   prgm_new_name_cursor                  = 0;   /* insertion point within name [0,len] */
static uint8_t   prgm_new_slot                         = 0;   /* slot index being created */
static lv_obj_t *prgm_new_title_lbl                    = NULL; /* shows "PrgmX:typed_name" */
static lv_obj_t *prgm_new_cursor_box                   = NULL;
static lv_obj_t *prgm_new_cursor_inner                 = NULL;

/* PRGM ERASE confirmation state */
static bool    prgm_erase_confirm        = false;
static uint8_t prgm_erase_confirm_slot   = 0;   /* actual slot index to erase */
static uint8_t prgm_erase_confirm_choice = 0;   /* 0=do not erase, 1=erase */

/* PRGM runtime Menu( screen — shown during program execution */
static lv_obj_t *ui_prgm_menu_screen = NULL;
static lv_obj_t *prgm_menu_title_lbl = NULL;
static lv_obj_t *prgm_menu_item_labels[MENU_VISIBLE_ROWS];
static lv_obj_t *prgm_menu_scroll_ind[2];

/* PRGM menu / editor static data */
static const char *const prgm_tab_names[PRGM_TAB_COUNT] = {"EXEC", "EDIT", "ERASE"};
static const int         prgm_tab_x[PRGM_TAB_COUNT]     = {4, 80, 157};

/* Forward declarations for descriptor */
static void prgm_exec_on_select(int idx, lv_obj_t *screen);
static void prgm_edit_on_select(int idx, lv_obj_t *screen);
static void prgm_erase_on_select(int idx, lv_obj_t *screen);
static void prgm_on_cancel(lv_obj_t *screen);
static bool prgm_on_extra(Token_t t, MenuScreen_t *ms);

static void prgm_get_label(int idx, char *buf, size_t bufsz)
{
    char id[3];
    Prgm_SlotId((uint8_t)idx, id);
    const char *name = Prgm_GetName((uint8_t)idx);
    if (name[0] != '\0')
        snprintf(buf, bufsz, "%s:Prgm%s  %s", id, id, name);
    else
        snprintf(buf, bufsz, "%s:Prgm%s", id, id);
}

static const MenuTabDesc_t s_prgm_tabs[PRGM_TAB_COUNT] = {
    {PRGM_MAX_PROGRAMS, NULL, prgm_get_label, prgm_exec_on_select},
    {PRGM_MAX_PROGRAMS, NULL, prgm_get_label, prgm_edit_on_select},
    {PRGM_MAX_PROGRAMS, NULL, prgm_get_label, prgm_erase_on_select},
};

static const MenuScreenDesc_t s_prgm_desc = {
    .tab_count     = PRGM_TAB_COUNT,
    .tab_names     = prgm_tab_names,
    .tab_x         = prgm_tab_x,
    .default_tab   = 0,
    .title         = NULL,
    .tabs          = s_prgm_tabs,
    .left_mode     = 0,
    .right_mode    = 0,
    .on_cancel     = prgm_on_cancel,
    .on_tab_switch = NULL,
    .on_extra      = prgm_on_extra,
};

/*===========================================================================
 * PRGM — program editor callbacks registered with prgm_editor.c
 *===========================================================================*/

/* Called by prgm_editor.c when the user navigates UP from line 0 col 0
 * in an editor opened from the new-name screen. */
static void nav_up_to_new_name(void)
{
    prgm_new_name_cursor = prgm_new_name_len; /* cursor at end of name */
    Platform_LvglLock();
    lv_obj_clear_flag(ui_prgm_new_screen, LV_OBJ_FLAG_HIDDEN);
    PrgmUi_UpdateNameDisplay();
    Platform_LvglUnlock();
}

/* Called by prgm_editor.c when CLEAR is pressed on an empty single-line
 * program — return to the PRGM menu browser on the EDIT tab. */
static void editor_return_to_menu(void)
{
    Platform_LvglLock();
    MenuScreen_SetTab(&s_prgm_ms, 1);  /* return to EDIT tab, resets cursor/scroll */
    lv_obj_clear_flag(s_prgm_ms.screen, LV_OBJ_FLAG_HIDDEN);
    Platform_LvglUnlock();
}

/*===========================================================================
 * PRGM — screen init
 *===========================================================================*/

/* Creates the PRGM main menu screen (hidden at startup). */
static void ui_init_prgm_screen(void)
{
    MenuScreen_Init(&s_prgm_ms, &s_prgm_desc, lv_scr_act());
}

/* Creates the PRGM NEW name-entry screen (hidden at startup).
 * Layout matches original TI-81: "PrgmX:typed_name" on row 0 with cursor,
 * then ":" on row 1 as the first (empty) code line stub. */
static void ui_init_prgm_new_screen(void)
{
    lv_obj_t *scr      = lv_scr_act();
    ui_prgm_new_screen = Ui_CreateScreen(scr);

    /* Row 0: "PrgmX:name" — updated dynamically in PrgmUi_UpdateNameDisplay */
    prgm_new_title_lbl = lv_label_create(ui_prgm_new_screen);
    lv_obj_set_pos(prgm_new_title_lbl, 4, 4);
    lv_obj_set_style_text_font(prgm_new_title_lbl, &jetbrains_mono_24, 0);
    lv_obj_set_style_text_color(prgm_new_title_lbl, lv_color_hex(COLOR_YELLOW), 0);
    lv_label_set_text(prgm_new_title_lbl, "Prgm1:");

    /* Row 1: first code line stub */
    lv_obj_t *code_stub = lv_label_create(ui_prgm_new_screen);
    lv_obj_set_pos(code_stub, 4, 34);
    lv_obj_set_style_text_font(code_stub, &jetbrains_mono_24, 0);
    lv_obj_set_style_text_color(code_stub, lv_color_hex(COLOR_WHITE), 0);
    lv_label_set_text(code_stub, ":");

    Ui_CreateCursorBox(ui_prgm_new_screen, true,
                       &prgm_new_cursor_box, &prgm_new_cursor_inner);
}

/* Creates the runtime Menu( overlay screen (hidden at startup). */
static void ui_init_prgm_menu_screen(void)
{
    lv_obj_t *scr       = lv_scr_act();
    ui_prgm_menu_screen = Ui_CreateScreen(scr);

    prgm_menu_title_lbl = lv_label_create(ui_prgm_menu_screen);
    lv_obj_set_pos(prgm_menu_title_lbl, 4, 4);
    lv_obj_set_style_text_font(prgm_menu_title_lbl, &jetbrains_mono_24, 0);
    lv_obj_set_style_text_color(prgm_menu_title_lbl, lv_color_hex(COLOR_YELLOW), 0);
    lv_label_set_text(prgm_menu_title_lbl, "");

    for (int i = 0; i < MENU_VISIBLE_ROWS; i++) {
        prgm_menu_item_labels[i] = lv_label_create(ui_prgm_menu_screen);
        lv_obj_set_pos(prgm_menu_item_labels[i], 4, 30 + i * 30);
        lv_obj_set_style_text_font(prgm_menu_item_labels[i], &jetbrains_mono_24, 0);
        lv_obj_set_style_text_color(prgm_menu_item_labels[i], lv_color_hex(COLOR_WHITE), 0);
        lv_label_set_text(prgm_menu_item_labels[i], "");
    }

    for (int i = 0; i < 2; i++) {
        int row                 = (i == 0) ? 0 : (MENU_VISIBLE_ROWS - 1);
        prgm_menu_scroll_ind[i] = lv_label_create(ui_prgm_menu_screen);
        lv_obj_set_pos(prgm_menu_scroll_ind[i], 18, 30 + row * 30);
        lv_obj_set_style_text_font(prgm_menu_scroll_ind[i], &jetbrains_mono_24, 0);
        lv_obj_set_style_text_color(prgm_menu_scroll_ind[i], lv_color_hex(COLOR_AMBER), 0);
        lv_obj_set_style_bg_color(prgm_menu_scroll_ind[i], lv_color_hex(COLOR_BLACK), 0);
        lv_obj_set_style_bg_opa(prgm_menu_scroll_ind[i], LV_OPA_COVER, 0);
        lv_obj_set_style_pad_all(prgm_menu_scroll_ind[i], 0, 0);
        lv_label_set_text(prgm_menu_scroll_ind[i], i == 0 ? "\xE2\x86\x91" : "\xE2\x86\x93");
        lv_obj_add_flag(prgm_menu_scroll_ind[i], LV_OBJ_FLAG_HIDDEN);
    }
}

/*===========================================================================
 * Slot & display utilities
 *===========================================================================*/

/* Returns true if the slot has a program (name is non-empty). */
bool PrgmUi_SlotIsUsed(uint8_t slot)
{
    return Prgm_IsSlotOccupied(slot);
}

/* Updates PRGM menu labels.  Must be called under Platform_LvglLock.
 * For the ERASE confirmation dialog, overrides item labels directly;
 * otherwise delegates to MenuScreen_UpdateDisplay. */
void PrgmUi_UpdateDisplay(void)
{
    if (prgm_erase_confirm) {
        char id[3];
        char title[20];
        Prgm_SlotId(prgm_erase_confirm_slot, id);
        const char *cname = Prgm_GetName(prgm_erase_confirm_slot);
        if (cname[0] != '\0')
            snprintf(title, sizeof(title), "Prgm%s  %s", id, cname);
        else
            snprintf(title, sizeof(title), "Prgm%s", id);
        lv_label_set_text(s_prgm_ms.item_labels[0], title);
        lv_obj_set_style_text_color(s_prgm_ms.item_labels[0], lv_color_hex(COLOR_WHITE), 0);
        lv_label_set_text(s_prgm_ms.item_labels[1], "1:Do not erase");
        lv_obj_set_style_text_color(s_prgm_ms.item_labels[1],
                                    lv_color_hex(prgm_erase_confirm_choice == 0 ? COLOR_YELLOW : COLOR_WHITE), 0);
        lv_label_set_text(s_prgm_ms.item_labels[2], "2:Erase");
        lv_obj_set_style_text_color(s_prgm_ms.item_labels[2],
                                    lv_color_hex(prgm_erase_confirm_choice == 1 ? COLOR_YELLOW : COLOR_WHITE), 0);
        for (int i = 3; i < MENU_VISIBLE_ROWS; i++)
            lv_label_set_text(s_prgm_ms.item_labels[i], "");
        lv_obj_add_flag(s_prgm_ms.scroll_ind[0], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_prgm_ms.scroll_ind[1], LV_OBJ_FLAG_HIDDEN);
        return;
    }
    MenuScreen_UpdateDisplay(&s_prgm_ms);
}

/*===========================================================================
 * New-name screen cursor/display
 *===========================================================================*/

/* Count UTF-8 glyphs in the first byte_len bytes of s. */
static uint32_t prgm_name_glyph_count(const char *s, uint8_t byte_len)
{
    uint32_t count = 0;
    uint8_t  i     = 0;
    while (i < byte_len) {
        uint8_t c = (uint8_t)s[i];
        if (c < 0x80) i += 1;
        else if (c < 0xE0) i += 2;
        else if (c < 0xF0) i += 3;
        else i += 4;
        count++;
    }
    return count;
}

/* Must NOT acquire Platform_LvglLock() — called from LVGL timer; lock already held. */
void PrgmUi_UpdateNameCursor(void)
{
    if (prgm_new_cursor_box == NULL || prgm_new_title_lbl == NULL) return;
    uint32_t glyph_idx = 6u + prgm_name_glyph_count(prgm_new_name, prgm_new_name_cursor);
    Ui_RenderCursor(prgm_new_cursor_box, prgm_new_cursor_inner,
                    prgm_new_title_lbl, glyph_idx,
                    Calc_GetCursorVisible(), Calc_GetMode(), false);
}

/* Updates the new-program name-entry label and cursor.  Caller must hold Platform_LvglLock(). */
void PrgmUi_UpdateNameDisplay(void)
{
    /* Build "PrgmX:typed_name" in one buffer; cursor glyph index = 6 + name glyphs.
     * θ is 2 UTF-8 bytes but 1 glyph, so "Prgmθ:" is always 6 glyphs. */
    char id[3];
    Prgm_SlotId(prgm_new_slot, id);
    char buf[4 + 2 + 1 + PRGM_NAME_BYTE_LEN + 1]; /* "Prgm" + id(≤2) + ":" + name + NUL */
    snprintf(buf, sizeof(buf), "Prgm%s:%s", id, prgm_new_name);
    lv_label_set_text(prgm_new_title_lbl, buf);
    uint32_t glyph_idx = 6u + prgm_name_glyph_count(prgm_new_name, prgm_new_name_cursor);
    Ui_RenderCursor(prgm_new_cursor_box, prgm_new_cursor_inner,
                    prgm_new_title_lbl, glyph_idx,
                    Calc_GetCursorVisible(), Calc_GetMode(), false);
}

/*===========================================================================
 * PrgmUi_FlattenToStore — declared in ui_prgm.h for sub-menu backward compat.
 * Delegates to prgm_editor.c.
 *===========================================================================*/

void PrgmUi_FlattenToStore(void)
{
    PrgmEditor_FlattenToStore();
}

/*===========================================================================
 * PRGM slot browser — menu token handlers
 *===========================================================================*/

/* Handle keys while the ERASE confirmation dialog is active. */
static bool handle_erase_confirm(Token_t t)
{
    switch (t) {
    case TOKEN_UP:
    case TOKEN_DOWN:
        prgm_erase_confirm_choice ^= 1;
        Platform_LvglLock();
        PrgmUi_UpdateDisplay();
        Platform_LvglUnlock();
        return true;
    case TOKEN_1:
        /* Immediately cancel (A4) */
        prgm_erase_confirm = false;
        Platform_LvglLock();
        PrgmUi_UpdateDisplay();
        Platform_LvglUnlock();
        return true;
    case TOKEN_2:
        /* Immediately erase (A4) */
        Prgm_ClearSlot(prgm_erase_confirm_slot);
        prgm_erase_confirm = false;
        Platform_LvglLock();
        PrgmUi_UpdateDisplay();
        Platform_LvglUnlock();
        return true;
    case TOKEN_ENTER:
        if (prgm_erase_confirm_choice == 1)
            Prgm_ClearSlot(prgm_erase_confirm_slot);
        prgm_erase_confirm = false;
        Platform_LvglLock();
        PrgmUi_UpdateDisplay();
        Platform_LvglUnlock();
        return true;
    case TOKEN_CLEAR:
        prgm_erase_confirm = false;
        Platform_LvglLock();
        PrgmUi_UpdateDisplay();
        Platform_LvglUnlock();
        return true;
    default:
        return true; /* absorb all other keys during confirmation */
    }
}

/* ENTER on the EXEC tab: insert prgmNAME into the calculator expression (C1). */
static void enter_exec_tab(int abs_pos)
{
    if (abs_pos >= PRGM_MAX_PROGRAMS) return;
    char slot_id[3];
    Prgm_SlotId((uint8_t)abs_pos, slot_id);
    const char *uname = Prgm_GetName((uint8_t)abs_pos);
    char        tmp[MAX_EXPR_LEN];
    snprintf(tmp, MAX_EXPR_LEN, "prgm%s",
             uname[0] != '\0' ? uname : slot_id);
    ExprEditor_LoadStr(tmp);
    CalcMode_t exec_ret       = s_prgm_ms.nav.return_mode;
    s_prgm_ms.nav.return_mode = MODE_NORMAL;
    Calc_SetMode(exec_ret);
    Platform_LvglLock();
    lv_obj_add_flag(s_prgm_ms.screen, LV_OBJ_FLAG_HIDDEN);
    Platform_LvglUnlock();
    Ui_UpdateCalculatorDisplay();
}

/* ENTER on the EDIT tab: open editor for used slot, name-entry for empty slot. */
static void enter_edit_tab(int abs_pos)
{
    if (abs_pos >= PRGM_MAX_PROGRAMS) return;
    bool has_name = PrgmUi_SlotIsUsed((uint8_t)abs_pos);
    bool has_body = (Prgm_GetBody((uint8_t)abs_pos)[0] != '\0');
    if (has_name || has_body) {
        /* a slot with a body but no name opens straight in the editor */
        Platform_LvglLock();
        lv_obj_add_flag(s_prgm_ms.screen, LV_OBJ_FLAG_HIDDEN);
        Platform_LvglUnlock();
        PrgmEditor_Open((uint8_t)abs_pos, false);
    } else {
        /* Empty slot — show name-entry screen; auto-engage ALPHA */
        prgm_new_slot        = (uint8_t)abs_pos;
        prgm_new_name_len    = 0;
        prgm_new_name_cursor = 0;
        memset(prgm_new_name, 0, sizeof(prgm_new_name));
        Platform_LvglLock();
        lv_obj_add_flag(s_prgm_ms.screen, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(ui_prgm_new_screen, LV_OBJ_FLAG_HIDDEN);
        PrgmUi_UpdateNameDisplay();
        Platform_LvglUnlock();
        Calc_SetMode(MODE_ALPHA_LOCK);
        Calc_SetReturnMode(MODE_PRGM_NEW_NAME);
    }
}

/* ENTER on the ERASE tab: show confirmation dialog for selected slot (A1). */
static void enter_erase_tab(int abs_pos)
{
    if (abs_pos >= PRGM_MAX_PROGRAMS) return;
    /* Position cursor/scroll so the selected slot is visible after dismiss */
    s_prgm_ms.nav.scroll      = (abs_pos >= MENU_VISIBLE_ROWS)
                                    ? (uint8_t)(abs_pos - MENU_VISIBLE_ROWS + 1)
                                    : 0;
    s_prgm_ms.nav.cursor      = (uint8_t)(abs_pos - (int)s_prgm_ms.nav.scroll);
    prgm_erase_confirm        = true;
    prgm_erase_confirm_slot   = (uint8_t)abs_pos;
    prgm_erase_confirm_choice = 0;
    Platform_LvglLock();
    PrgmUi_UpdateDisplay();
    Platform_LvglUnlock();
}

static void prgm_exec_on_select(int idx, lv_obj_t *screen)
{
    (void)screen;
    enter_exec_tab(idx);
}

static void prgm_edit_on_select(int idx, lv_obj_t *screen)
{
    (void)screen;
    enter_edit_tab(idx);
}

static void prgm_erase_on_select(int idx, lv_obj_t *screen)
{
    (void)screen;
    enter_erase_tab(idx);
}

static void prgm_on_cancel(lv_obj_t *screen)
{
    (void)screen;
    prgm_erase_confirm = false;
    Ui_MenuClose(TOKEN_PRGM);
    Ui_UpdateCalculatorDisplay();
}

static bool prgm_on_extra(Token_t t, MenuScreen_t *ms)
{
    if (t == TOKEN_PRGM) {
        prgm_on_cancel(NULL);
        return true;
    }
    if (t >= TOKEN_A && t <= TOKEN_Z) {
        int slot = 10 + (int)(t - TOKEN_A);
        if (slot < PRGM_MAX_PROGRAMS) {
            const MenuTabDesc_t *tab = &ms->desc->tabs[ms->active_tab];
            if (tab->on_select) tab->on_select(slot, ms->screen);
        }
        return true;
    }
    if (t == TOKEN_THETA) {
        const MenuTabDesc_t *tab = &ms->desc->tabs[ms->active_tab];
        if (tab->on_select) tab->on_select(36, ms->screen);
        return true;
    }
    return MenuScreen_DefaultExtra(t, ms);
}

bool PrgmUi_HandleMenuKey(Token_t t)
{
    if (prgm_erase_confirm)
        return handle_erase_confirm(t);
    return MenuScreen_HandleToken(&s_prgm_ms, t);
}

/* Insert one glyph (1 or 2 UTF-8 bytes) at the name cursor, up to
 * PRGM_NAME_LEN glyphs. */
static void name_insert(const char *glyph)
{
    size_t n = strlen(glyph);
    if (prgm_name_glyph_count(prgm_new_name, prgm_new_name_len) >= PRGM_NAME_LEN) return;
    memmove(prgm_new_name + prgm_new_name_cursor + n,
            prgm_new_name + prgm_new_name_cursor,
            prgm_new_name_len - prgm_new_name_cursor + 1u);
    memcpy(prgm_new_name + prgm_new_name_cursor, glyph, n);
    prgm_new_name_cursor += (uint8_t)n;
    prgm_new_name_len += (uint8_t)n;
    Platform_LvglLock();
    PrgmUi_UpdateNameDisplay();
    Platform_LvglUnlock();
}

/* Start of the glyph before the cursor (skips UTF-8 continuation bytes). */
static uint8_t name_prev_glyph(void)
{
    uint8_t i = prgm_new_name_cursor;
    if (i > 0) i--;
    while (i > 0 && ((uint8_t)prgm_new_name[i] & 0xC0u) == 0x80u)
        i--;
    return i;
}

/* Byte after the glyph at the cursor. */
static uint8_t name_next_glyph(void)
{
    uint8_t c = (uint8_t)prgm_new_name[prgm_new_name_cursor];
    return (uint8_t)(prgm_new_name_cursor + (c < 0x80u ? 1 : c < 0xE0u ? 2
                                                         : c < 0xF0u   ? 3
                                                                       : 4));
}

/* ENTER or DOWN: keep the name (it is optional) and edit the body. */
static void name_done(void)
{
    if (prgm_new_name_len > 0) Prgm_SetName(prgm_new_slot, prgm_new_name);
    Platform_LvglLock();
    lv_obj_add_flag(ui_prgm_new_screen, LV_OBJ_FLAG_HIDDEN);
    Platform_LvglUnlock();
    PrgmEditor_SetNavUpCallback(nav_up_to_new_name);
    PrgmEditor_Open(prgm_new_slot, true);
}

/* Naming a new program (p. 8-4): letters and θ in alpha-lock, digits and
 * '.' after ALPHA turns it off; the name is up to 8 characters. */
bool PrgmUi_HandleNameKey(Token_t t)
{
    char glyph[2] = {0};
    switch (t) {
    case TOKEN_A ... TOKEN_Z:
        glyph[0] = (char)('A' + (t - TOKEN_A));
        name_insert(glyph);
        return true;
    case TOKEN_0 ... TOKEN_9:
        glyph[0] = (char)('0' + (t - TOKEN_0));
        name_insert(glyph);
        return true;
    case TOKEN_DECIMAL: name_insert("."); return true;
    case TOKEN_THETA: name_insert("\xCE\xB8"); return true;   /* θ, U+03B8 */
    case TOKEN_DEL:
        if (prgm_new_name_cursor > 0) {
            uint8_t from = name_prev_glyph(), to = prgm_new_name_cursor;
            memmove(prgm_new_name + from, prgm_new_name + to, prgm_new_name_len - to + 1u);
            prgm_new_name_len -= (uint8_t)(to - from);
            prgm_new_name_cursor = from;
            Platform_LvglLock();
            PrgmUi_UpdateNameDisplay();
            Platform_LvglUnlock();
        }
        return true;
    case TOKEN_LEFT:
    case TOKEN_RIGHT:
        if (t == TOKEN_LEFT ? prgm_new_name_cursor > 0 : prgm_new_name_cursor < prgm_new_name_len) {
            prgm_new_name_cursor = (t == TOKEN_LEFT) ? name_prev_glyph() : name_next_glyph();
            Platform_LvglLock();
            PrgmUi_UpdateNameCursor();
            Platform_LvglUnlock();
        }
        return true;
    case TOKEN_DOWN:
    case TOKEN_ENTER:
        name_done();
        return true;
    case TOKEN_CLEAR:
    case TOKEN_PRGM:                    /* cancel: back to the PRGM menu */
        Calc_SetMode(MODE_PRGM_MENU);
        Platform_LvglLock();
        lv_obj_add_flag(ui_prgm_new_screen, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_prgm_ms.screen, LV_OBJ_FLAG_HIDDEN);
        PrgmUi_UpdateDisplay();
        Platform_LvglUnlock();
        return true;
    default:                            /* other screens' keys leave name entry */
        Calc_SetMode(MODE_NORMAL);
        Platform_LvglLock();
        lv_obj_add_flag(ui_prgm_new_screen, LV_OBJ_FLAG_HIDDEN);
        Platform_LvglUnlock();
        return false;
    }
}

bool PrgmUi_HandleEditorKey(Token_t t)
{
    return PrgmEditor_HandleToken(t);
}

void PrgmUi_ReturnToEditor(lv_obj_t *hide_screen)
{
    Calc_SetMode(MODE_PRGM_EDITOR);
    Platform_LvglLock();
    lv_obj_add_flag(hide_screen, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(PrgmEditor_GetScreen(), LV_OBJ_FLAG_HIDDEN);
    PrgmEditor_RefreshDisplay();
    Platform_LvglUnlock();
}

void PrgmUi_SwitchSubmenuTab(lv_obj_t *hide_screen, CalcMode_t to_mode)
{
    Calc_SetMode(to_mode);
    Platform_LvglLock();
    lv_obj_add_flag(hide_screen, LV_OBJ_FLAG_HIDDEN);
    if (to_mode == MODE_PRGM_CTL_MENU)
        PrgmCtl_Show();
    else if (to_mode == MODE_PRGM_IO_MENU)
        PrgmIo_Show();
    else if (to_mode == MODE_PRGM_MODE_NUMBER)
        PrgmMode_ShowNumber();
    else if (to_mode == MODE_PRGM_MODE_GRAPH)
        PrgmMode_ShowGraph();
    else
        PrgmExecMenu_Show();
    Platform_LvglUnlock();
}


/** Show (or refresh) the runtime Menu( overlay.  Must be called under Platform_LvglLock(). */
void PrgmUi_ShowMenu(const char *title,
                     const char  texts[][PRGM_MAX_LINE_LEN],
                     uint8_t count, uint8_t cursor, uint8_t scroll)
{
    lv_label_set_text(prgm_menu_title_lbl, title);
    for (int i = 0; i < MENU_VISIBLE_ROWS; i++) {
        int idx = (int)scroll + i;
        if (idx < (int)count) {
            char buf[PRGM_MAX_LINE_LEN + 4];
            snprintf(buf, sizeof(buf), "%d:%s", idx + 1, texts[idx]);
            lv_label_set_text(prgm_menu_item_labels[i], buf);
            lv_obj_set_style_text_color(prgm_menu_item_labels[i],
                                        lv_color_hex(idx == (int)cursor ? COLOR_YELLOW : COLOR_WHITE), 0);
        } else {
            lv_label_set_text(prgm_menu_item_labels[i], "");
        }
    }
    if (scroll > 0)
        lv_obj_clear_flag(prgm_menu_scroll_ind[0], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(prgm_menu_scroll_ind[0], LV_OBJ_FLAG_HIDDEN);
    if ((int)(scroll + MENU_VISIBLE_ROWS) < (int)count)
        lv_obj_clear_flag(prgm_menu_scroll_ind[1], LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(prgm_menu_scroll_ind[1], LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(ui_prgm_menu_screen, LV_OBJ_FLAG_HIDDEN);
}

/** Hide the runtime Menu( overlay.  Must be called under Platform_LvglLock(). */
void PrgmUi_HideMenu(void)
{
    if (ui_prgm_menu_screen)
        lv_obj_add_flag(ui_prgm_menu_screen, LV_OBJ_FLAG_HIDDEN);
}

/*---------------------------------------------------------------------------
 * Embedded PrgmOutput_t adapter — translates executor callbacks into LVGL/
 * graph calls.  Registered via Prgm_SetOutput() in PrgmUi_Init().
 *---------------------------------------------------------------------------*/

static void hw_disp_text(const char *expr, const char *result)
{
    CalcHistory_Commit(expr, result, false, 0, 0, 0);
    Platform_LvglLock();
    CalcHistory_UpdateDisplay();
    Platform_LvglUnlock();
}

static void hw_prog_done(void)
{
    CalcHistory_Commit("", "Done", false, 0, 0, 0);
    Platform_LvglLock();
    CalcHistory_UpdateDisplay();
    Platform_LvglUnlock();
}

static void hw_clr_home(void)
{
    Platform_LvglLock();
    CalcHistory_UpdateDisplay();
    Platform_LvglUnlock();
}

/* The error that stopped graphing, if any: the program's to report, at its
 * line, so the dispatcher mustn't show it too. */
static CalcError_t take_plot_error(void)
{
    GraphPlotError_t e;
    return Graph_TakePlotError(&e) ? e.err : CALC_OK;
}

static CalcError_t hw_disp_graph(void)
{
    Platform_LvglLock();
    Ui_HideAllScreens();
    Graph_SetVisible(true);
    Platform_LvglUnlock();
    Platform_Delay(20);   /* let the render loop show the graph screen */
    Graph_Render();
    return take_plot_error();
}

static void hw_show_home(void)
{
    Platform_LvglLock();
    Ui_HideAllScreens();
    UiDisplay_Refresh();
    Platform_LvglUnlock();
}

static void hw_input_ready(void)
{
    ExprEditor_Clear();
    Ui_UpdateCalculatorDisplay();
}

static void hw_running(bool on)
{
    if (on) ExprEditor_Clear();
    Calc_SetMode(on ? MODE_PRGM_RUNNING : MODE_NORMAL);
}

/* Function/Param, Connected/Dot… from a program: the same setters as the
 * MODE screen (ui_mode.c). */
static void hw_graph_mode(PrgmGraphSetting_t setting, bool on)
{
    switch (setting) {
    case PRGM_GRAPH_PARAM: Graph_SetParamMode(on); break;
    case PRGM_GRAPH_CONNECTED: Graph_SetConnectedMode(on); break;
    case PRGM_GRAPH_SEQUENTIAL: Graph_SetSequentialMode(on); break;
    case PRGM_GRAPH_GRID: Graph_SetGridOn(on); break;
    case PRGM_GRAPH_POLAR: Graph_SetPolarDisplay(on); break;
    }
}

/* Called when the user presses ENTER after exploring the graph via a no-arg
 * Input command.  Stores cursor (X, Y) into the corresponding calc variables,
 * returns to the home screen, and resumes program execution. */
static void prgm_graph_resume(double x, double y)
{
    CalcState_Get()->vars['X' - 'A'] = x;
    CalcState_Get()->vars['Y' - 'A'] = y;
    Platform_LvglLock();
    Ui_HideAllScreens();
    UiDisplay_Refresh();
    Platform_LvglUnlock();
    Calc_SetMode(MODE_PRGM_RUNNING);
    Prgm_ClearInputWait();
    Prgm_RunLoop();
}

/* Called when the user presses CLEAR during graph-exploration Input.
 * Aborts the program and returns to the home screen in normal mode. */
static void prgm_graph_abort(void)
{
    Prgm_ResetExecutionState();
    ExprEditor_Clear();
    Calc_SetMode(MODE_NORMAL);
    Platform_LvglLock();
    Ui_HideAllScreens();
    UiDisplay_Refresh();
    Platform_LvglUnlock();
}

static CalcError_t hw_input_graph(void)
{
    Graph_StartPrgmInput(prgm_graph_resume, prgm_graph_abort);
    return take_plot_error();
}
static void hw_error(CalcError_t err, uint8_t slot, uint16_t line)
{
    ExprEditor_Clear();
    Platform_LvglLock();
    Ui_HideAllScreens();
    Platform_LvglUnlock();
    Error_OpenProgram(err, slot, line);
}

static const PrgmOutput_t k_hw_output = {
    .disp_text   = hw_disp_text,
    .prog_done   = hw_prog_done,
    .clr_home    = hw_clr_home,
    .disp_graph  = hw_disp_graph,
    .show_home   = hw_show_home,
    .input_ready = hw_input_ready,
    .input_graph = hw_input_graph,
    .error       = hw_error,
    .running     = hw_running,
    .graph_mode  = hw_graph_mode,
};

void PrgmUi_Init(void)
{
    Prgm_SetOutput(&k_hw_output);
    ui_init_prgm_screen();
    ui_init_prgm_new_screen();
    ui_init_prgm_menu_screen();

    PrgmEditor_SetReturnToMenuCallback(editor_return_to_menu);
    lv_obj_t *scr = lv_scr_act();
    PrgmEditor_InitScreen(scr);

    /* CTL/I/O/EXEC/MODE sub-menus — init order must follow PrgmEditor_InitScreen */
    PrgmCtl_Init(scr);
    PrgmIo_Init(scr);
    PrgmExecMenu_Init(scr);
    PrgmMode_Init(scr);
}

/* Caller must hold Platform_LvglLock(). */
bool Prgm_IsEditorScreenVisible(void)
{
    lv_obj_t *s = PrgmEditor_GetScreen();
    return s != NULL && !lv_obj_has_flag(s, LV_OBJ_FLAG_HIDDEN);
}

/* Caller must hold Platform_LvglLock(). */
bool Prgm_IsNewScreenVisible(void)
{
    return ui_prgm_new_screen != NULL &&
           !lv_obj_has_flag(ui_prgm_new_screen, LV_OBJ_FLAG_HIDDEN);
}

/* Caller must hold Platform_LvglLock(). */
void PrgmUi_HideScreens(void)
{
    if (s_prgm_ms.screen) lv_obj_add_flag(s_prgm_ms.screen, LV_OBJ_FLAG_HIDDEN);
    if (ui_prgm_new_screen) lv_obj_add_flag(ui_prgm_new_screen, LV_OBJ_FLAG_HIDDEN);
    lv_obj_t *es = PrgmEditor_GetScreen();
    if (es) lv_obj_add_flag(es, LV_OBJ_FLAG_HIDDEN);
    PrgmCtl_Hide();
    PrgmIo_Hide();
    PrgmExecMenu_Hide();
    PrgmMode_HideNumber();
    PrgmMode_HideGraph();
    if (ui_prgm_menu_screen) lv_obj_add_flag(ui_prgm_menu_screen, LV_OBJ_FLAG_HIDDEN);
}

void PrgmUi_Reset(CalcMode_t target_mode)
{
    if (target_mode == MODE_PRGM_MENU) {
        s_prgm_ms.nav.return_mode = Calc_GetMode();
        Calc_SetMode(MODE_PRGM_MENU);
        Platform_LvglLock();
        lv_obj_clear_flag(s_prgm_ms.screen, LV_OBJ_FLAG_HIDDEN);
        MenuScreen_ResetAndShow(&s_prgm_ms);
        Platform_LvglUnlock();
    } else if (target_mode == MODE_PRGM_RUNNING) {
        s_prgm_ms.nav.return_mode = Calc_GetMode();
        Prgm_RunStart(PrgmEditor_GetSlot());   /* sets MODE_PRGM_RUNNING (hw_running) */
    }
}

void PrgmUi_MenuOpen(CalcMode_t return_to)
{
    s_prgm_ms.nav.return_mode = return_to;
    Calc_SetMode(MODE_PRGM_MENU);
    Platform_LvglLock();
    lv_obj_clear_flag(s_prgm_ms.screen, LV_OBJ_FLAG_HIDDEN);
    MenuScreen_ResetAndShow(&s_prgm_ms);
    Platform_LvglUnlock();
}

CalcMode_t PrgmUi_MenuClose(void)
{
    CalcMode_t ret            = s_prgm_ms.nav.return_mode;
    s_prgm_ms.nav.return_mode = MODE_NORMAL;
    s_prgm_ms.active_tab      = 0;
    s_prgm_ms.nav.cursor      = 0;
    s_prgm_ms.nav.scroll      = 0;
    return ret;
}

/**
 * @brief Token handler for MODE_PRGM_RUNNING.
 *
 * Intercepts tokens while a program is executing (waiting at Pause/Input/
 * Prompt).  ENTER resumes; other tokens feed the expression input buffer
 * while waiting for Input/Prompt. ON breaks (route_token_on, ERROR 13).
 *
 * It is UI code, not executor code: it feeds keys to Input_HandleKey()
 * and the expression editor.
 */
bool PrgmUi_HandleRunningKey(Token_t t)
{
    if (Prgm_IsWaitingInput()) {
        if (t == TOKEN_ENTER) {
            char input_var = Prgm_GetInputVar();
            if (input_var != 0) {
                /* Evaluate and store to the target variable */
                const char  *ebuf = ExprEditor_GetBuf();
                CalcResult_t r    = Calc_Evaluate(CalcState_Get(), ebuf);
                if (r.error != CALC_OK) {      /* the entry is wrong: stop, as on the home screen */
                    Prgm_ResetExecutionState();
                    Error_Open(r.error, ebuf, r.error_offset, true);
                    return true;
                }
                char res_buf[MAX_RESULT_LEN];
                UiDisplay_FormatResult(&r, res_buf, MAX_RESULT_LEN);
                if (r.error == CALC_OK && !r.has_matrix) {
                    CalcState_Get()->vars[input_var - 'A'] = r.value;
                    /* ans already updated by UiDisplay_FormatResult */
                }
                /* Append expression + result to history */
                CalcHistory_Commit(ebuf, res_buf, false, 0, 0, 0);
            }
            ExprEditor_Clear();
            Prgm_ClearInputWait();
            Platform_LvglLock();
            CalcHistory_UpdateDisplay();
            Platform_LvglUnlock();
            Prgm_RunLoop();  /* resume execution */
            return true;
        }
        if (t == TOKEN_DEL) {
            ExprEditor_Delete();
            Ui_UpdateCalculatorDisplay();
            return true;
        }
        if (t == TOKEN_CLEAR) {
            ExprEditor_Clear();
            Ui_UpdateCalculatorDisplay();
            return true;
        }
        /* Block keys that would navigate away or change mode */
        switch (t) {
        case TOKEN_GRAPH:
        case TOKEN_Y_EQUALS:
        case TOKEN_RANGE:
        case TOKEN_ZOOM:
        case TOKEN_TRACE:
        case TOKEN_MATH:
        case TOKEN_TEST:
        case TOKEN_MATRX:
        case TOKEN_PRGM:
        case TOKEN_STO:
        case TOKEN_INS:
        case TOKEN_LEFT:
        case TOKEN_RIGHT:
        case TOKEN_UP:
        case TOKEN_DOWN:
        case TOKEN_2ND:
        case TOKEN_ALPHA:
        case TOKEN_A_LOCK:
        case TOKEN_QUIT:
            return true; /* consume silently */
        default: {
            /* Route expression tokens through the normal-mode handler.
             * Safe subset: expression-building keys never change current_mode. */
            CalcMode_t saved = Calc_GetMode();
            Calc_SetMode(MODE_NORMAL);
            Input_HandleKey(t);
            Calc_SetMode(saved);
            return true;
        }
        }
    }

    return true; /* consume all tokens while running */
}
