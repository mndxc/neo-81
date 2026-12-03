/**
 * @file    ui_prgm_mode.h
 * @brief   PRGM MODE sub-menu (NUMBER and GRAPH tabs).
 *
 * Accessed via [MODE] from the program editor.  The NUMBER tab inserts
 * display/angle mode commands (Norm, Sci, Eng, Fix, Float, Rad, Deg);
 * the GRAPH tab inserts graph-mode commands (Function, Param, Connected,
 * Dot, Sequence, Simul, Grid Off, Grid On, Rect, Polar).
 *
 * Guidebook reference: p. 8-16 / 8-18, "Setting Modes from a Program".
 */
#ifndef UI_PRGM_MODE_H
#define UI_PRGM_MODE_H

#include "app_common.h"
#include "lvgl.h"
#include <stdbool.h>

void PrgmMode_Init(lv_obj_t *parent);
/** Unhide the NUMBER screen, reset navigation, and refresh.  Call under Platform_LvglLock(). */
void PrgmMode_ShowNumber(void);
/** Unhide the GRAPH screen, reset navigation, and refresh.  Call under Platform_LvglLock(). */
void PrgmMode_ShowGraph(void);
/** Hide the NUMBER screen.  NULL-safe. */
void PrgmMode_HideNumber(void);
/** Hide the GRAPH screen.  NULL-safe. */
void PrgmMode_HideGraph(void);
bool PrgmMode_HandleNumberKey(Token_t t);
bool PrgmMode_HandleGraphKey(Token_t t);

#endif /* UI_PRGM_MODE_H */
