/**
 * @file    ui_busy.h
 * @brief   The busy indicator: a box in the upper right of the screen while
 *          the calculator calculates, graphs or runs a program (guidebook
 *          p. 1-6, "Busy Indicator").
 *
 * Shows nest: the box stays until every Busy_Show() has had its
 * Busy_Hide(), so a program that graphs keeps it through the graph.
 */

#ifndef UI_BUSY_H
#define UI_BUSY_H

#include <stdbool.h>

/** Create the (hidden) box. Call once, LVGL locked. */
void Busy_Init(void);

/** Show the box, and when it appears, put it on the screen now: the work
 *  that follows may hold LVGL until it ends. LVGL locked. */
void Busy_Show(void);

/** End one Busy_Show(); the last one hides the box. LVGL locked. */
void Busy_Hide(void);

#endif /* UI_BUSY_H */
