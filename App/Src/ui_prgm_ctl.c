/**
 * @file    ui_prgm_ctl.c
 * @brief   PRGM CTL sub-menu — Lbl/Goto/If/IS>/DS</Pause/End/Stop.
 *
 * All navigation, display, and LVGL boilerplate is owned by MenuScreen_t
 * in ui_menu_screen.c.  This file contains only the string tables,
 * descriptor, and thin public-API wrappers.
 */

#include "ui_shared.h"
#include "ui_prgm.h"
#include "ui_prgm_ctl.h"
#include "prgm_editor.h"
#include "ui_palette.h"
#include "ui_menu_screen.h"

/*---------------------------------------------------------------------------
 * String tables
 *---------------------------------------------------------------------------*/

#define PRGM_CTL_ITEM_COUNT  8

static const char * const prgm_ctl_display[PRGM_CTL_ITEM_COUNT] = {
    "1:Lbl ",   "2:Goto ",  "3:If ",   "4:IS>(",
    "5:DS<(",   "6:Pause",  "7:End",   "8:Stop",
};
static const char * const prgm_ctl_insert[PRGM_CTL_ITEM_COUNT] = {
    "Lbl ",     "Goto ",    "If ",     "IS>(",
    "DS<(",     "Pause",    "End",     "Stop",
};

/*---------------------------------------------------------------------------
 * Descriptor
 *---------------------------------------------------------------------------*/

static const char * const s_tab_names[3] = {"CTL", "I/O", "EXEC"};
static const int           s_tab_x[3]    = {4, 80, 156};

static void ctl_on_select(int idx, lv_obj_t *screen)
{
    if (idx < PRGM_CTL_ITEM_COUNT) {
        PrgmEditor_InsertStr(prgm_ctl_insert[idx]);
        PrgmEditor_FlattenToStore();
    }
    PrgmUi_ReturnToEditor(screen);
}

/* tabs[3]: index 0 = CTL items; indices 1-2 are empty placeholders for the
 * visual tab bar (I/O and EXEC are on separate screens). */
static const MenuTabDesc_t s_ctl_tabs[3] = {
    { PRGM_CTL_ITEM_COUNT, prgm_ctl_display, NULL, ctl_on_select },
    { 0, NULL, NULL, NULL },
    { 0, NULL, NULL, NULL },
};

static const MenuScreenDesc_t s_ctl_desc = {
    .tab_count      = 3,
    .tab_names      = s_tab_names,
    .tab_x          = s_tab_x,
    .default_tab    = 0,
    .title          = NULL,
    .tabs           = s_ctl_tabs,
    .left_mode      = MODE_PRGM_EXEC_MENU,
    .right_mode     = MODE_PRGM_IO_MENU,
    .on_cancel      = PrgmUi_ReturnToEditor,
    .on_tab_switch  = PrgmUi_SwitchSubmenuTab,
    .on_extra       = NULL,
};

/*---------------------------------------------------------------------------
 * Public API
 *---------------------------------------------------------------------------*/

static MenuScreen_t s_ctl;
static lv_obj_t *ui_prgm_ctl_screen = NULL;

void PrgmCtl_Init(lv_obj_t *parent)
{
    MenuScreen_Init(&s_ctl, &s_ctl_desc, parent);
    ui_prgm_ctl_screen = s_ctl.screen;
}

void PrgmCtl_Show(void)
{
    lv_obj_clear_flag(ui_prgm_ctl_screen, LV_OBJ_FLAG_HIDDEN);
    MenuScreen_ResetAndShow(&s_ctl);
}
void PrgmCtl_Hide(void) { if (ui_prgm_ctl_screen) lv_obj_add_flag(ui_prgm_ctl_screen, LV_OBJ_FLAG_HIDDEN); }
void PrgmCtl_UpdateDisplay(void)  { MenuScreen_UpdateDisplay(&s_ctl); }
bool PrgmCtl_HandleKey(Token_t t)   { return MenuScreen_HandleToken(&s_ctl, t); }
