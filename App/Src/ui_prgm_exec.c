/**
 * @file    ui_prgm_exec.c
 * @brief   PRGM EXEC sub-menu — subroutine slot picker (37 slots: 1–9,0,A–Z,θ).
 *
 * All navigation, display, and LVGL boilerplate is owned by MenuScreen_t
 * in ui_menu_screen.c.  This file adds a get_label() callback for dynamic
 * slot labels and an on_extra() callback for the letter/theta shortcuts.
 */

#include "ui_shared.h"
#include "ui_prgm.h"
#include "ui_prgm_exec.h"
#include "prgm_editor.h"
#include "ui_palette.h"
#include "ui_menu_screen.h"
#include <stdio.h>

/*---------------------------------------------------------------------------
 * Descriptor callbacks
 *---------------------------------------------------------------------------*/

static const char * const s_tab_names[3] = {"CTL", "I/O", "EXEC"};
static const int           s_tab_x[3]    = {4, 80, 156};

static void exec_get_label(int slot, char *buf, size_t bufsz)
{
    char id[3];
    Prgm_SlotId((uint8_t)slot, id);
    const char *name = Prgm_GetName((uint8_t)slot);
    if (name[0] != '\0')
        snprintf(buf, bufsz, "%s:Prgm%s  %s", id, id, name);
    else
        snprintf(buf, bufsz, "%s:Prgm%s", id, id);
}

static void exec_on_select(int slot, lv_obj_t *screen)
{
    if (slot < PRGM_MAX_PROGRAMS) {
        char slot_id[3];
        Prgm_SlotId((uint8_t)slot, slot_id);
        const char *uname = Prgm_GetName((uint8_t)slot);
        char ins[PRGM_NAME_LEN + 6];  /* "prgm" + name/id + NUL */
        snprintf(ins, sizeof(ins), "prgm%s",
                 uname[0] != '\0' ? uname : slot_id);
        PrgmEditor_InsertStr(ins);
        PrgmEditor_FlattenToStore();
    }
    PrgmUi_ReturnToEditor(screen);
}

static bool exec_on_extra(Token_t t, MenuScreen_t *ms)
{
    int slot = -1;
    if (t >= TOKEN_A && t <= TOKEN_Z)
        slot = 10 + (int)(t - TOKEN_A);
    else if (t == TOKEN_THETA)
        slot = 36;
    if (slot >= 0 && slot < PRGM_MAX_PROGRAMS)
        exec_on_select(slot, ms->screen);
    return true;
}

/* tabs[3]: index 2 = EXEC items; indices 0 and 1 are empty placeholders
 * for the visual tab bar (CTL and I/O are on separate screens). */
static const MenuTabDesc_t s_exec_tabs[3] = {
    { 0, NULL, NULL, NULL },
    { 0, NULL, NULL, NULL },
    { PRGM_MAX_PROGRAMS, NULL, exec_get_label, exec_on_select },
};

static const MenuScreenDesc_t s_exec_desc = {
    .tab_count      = 3,
    .tab_names      = s_tab_names,
    .tab_x          = s_tab_x,
    .default_tab    = 2,
    .title          = NULL,
    .tabs           = s_exec_tabs,
    .left_mode      = MODE_PRGM_IO_MENU,
    .right_mode     = MODE_PRGM_CTL_MENU,
    .on_cancel      = PrgmUi_ReturnToEditor,
    .on_tab_switch  = PrgmUi_SwitchSubmenuTab,
    .on_extra       = exec_on_extra,
};

/*---------------------------------------------------------------------------
 * Public API
 *---------------------------------------------------------------------------*/

static MenuScreen_t s_exec;
static lv_obj_t *ui_prgm_exec_screen = NULL;

void PrgmExecMenu_Init(lv_obj_t *parent)
{
    MenuScreen_Init(&s_exec, &s_exec_desc, parent);
    ui_prgm_exec_screen = s_exec.screen;
}

void PrgmExecMenu_Show(void)
{
    lv_obj_clear_flag(ui_prgm_exec_screen, LV_OBJ_FLAG_HIDDEN);
    MenuScreen_ResetAndShow(&s_exec);
}
void PrgmExecMenu_Hide(void) { if (ui_prgm_exec_screen) lv_obj_add_flag(ui_prgm_exec_screen, LV_OBJ_FLAG_HIDDEN); }
void PrgmExecMenu_UpdateDisplay(void)  { MenuScreen_UpdateDisplay(&s_exec); }
bool PrgmExecMenu_HandleKey(Token_t t)   { return MenuScreen_HandleToken(&s_exec, t); }
