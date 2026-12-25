/**
 * @file    ui_main_display.h
 * @brief   ui_main_display.c: matrix ring writes, display accessors, and
 *          the top-level init call.
 *
 * Functions already declared in ui_shared.h (Ui_CreateCursorBox, Ui_RenderCursor,
 * Ui_CreateScreen, Ui_UpdateCalculatorDisplay, Ui_UpdateStatusBar,
 * Ui_HideAllScreens, Platform_LvglLock, Platform_LvglUnlock, etc.) and in calculator_core.h
 * (UiDisplay_Refresh, UiDisplay_OutputRow, UiDisplay_FormatResult) are NOT re-declared
 * here — include ui_shared.h or calculator_core.h as appropriate.
 */

#ifndef UI_MAIN_DISPLAY_H
#define UI_MAIN_DISPLAY_H

#include <stdint.h>
#include <stdbool.h>
#include "app_common.h"
#include "calc_engine.h"   /* CalcMatrix_t */
#include "calc_history.h"  /* HistoryEntry_t */

/*
 * Matrix ring write — called by commit_history_entry
 * in calculator_core.c to store a matrix result into the display ring before
 * passing the ring index/gen to CalcHistory_Commit.
 *
 * Copies calc_matrices[mat_idx] into the next ring slot and advances the write
 * counter.  Fills *ring_idx_out, *ring_gen_out, *rows_cache_out for the caller.
 */
void UiDisplay_PushMatrixToRing(uint8_t  mat_idx,
                                uint8_t *ring_idx_out,
                                uint8_t *ring_gen_out,
                                uint8_t *rows_cache_out);

/*
 * Returns the number of monospace characters that fit on one display row.
 * Used by Calc_HandleHistoryKey (calculator_core.c) to bound matrix scroll offsets.
 */
uint8_t UiDisplay_GetExprCharsPerRow(void);

/*
 * Returns the CalcMatrix_t for history entry e, or NULL if evicted from the ring.
 * Called by render_result_row (ui_main_display.c) and Calc_HandleHistoryKey
 * (calculator_core.c) to determine matrix scroll extents.
 */
const CalcMatrix_t *UiDisplay_GetHistoryMatrix(const HistoryEntry_t *e);

/*
 * The text on home-screen line @p row (0 = top), as last drawn; "" when the
 * row is out of range or the screen is not built yet.
 */
const char *UiDisplay_GetRowText(uint8_t row);

/*
 * Keep the screen as it is (true): the calculator still runs, but nothing it
 * draws is sent, until false draws it all again. For the console's test
 * pattern, which the blinking cursor would paint over. LVGL locked.
 */
void UiDisplay_PauseDrawing(bool pause);

/*
 * Perform the full main-screen UI initialisation sequence.
 * Creates display rows, registers the history display callback, and starts
 * the cursor blink timer.
 * Called from StartCalcCoreTask (mode_dispatcher.c) under Platform_LvglLock().
 */
void UiMainDisplay_Init(void);

#endif /* UI_MAIN_DISPLAY_H */
