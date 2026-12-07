/**
 * @file    calc_history.h
 * @brief   History ring buffer: expressions, results, recall, and matrix scroll state.
 *
 * Ownership: all history state is private to calc_history.c.
 *
 * CalcHistory_UpdateDisplay() is defined here (in calc_history.c) and
 * delegates to a callback registered by calculator_core.c at init time via
 * CalcHistory_RegisterDisplayCallback(UiDisplay_Refresh).  Callers must hold
 * the LVGL mutex when calling CalcHistory_UpdateDisplay().
 */

#ifndef APP_CALC_HISTORY_H
#define APP_CALC_HISTORY_H

#include "app_common.h"   /* MAX_EXPR_LEN */
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>       /* size_t */

/* ---- Constants ----------------------------------------------------------- */
/* Entries kept for the home screen. Every entry takes at least one of the
 * screen's 8 lines (DISP_ROW_COUNT), so 8 always fill it; older ones have
 * scrolled off the top (guidebook p. 1-6). */
#define HISTORY_LINE_COUNT   8
/* How far back ENTRY and UP reach: the TI-81 keeps only the last entry (p. 1-23). */
#define HISTORY_RECALL_DEPTH 1
#define MAX_RESULT_LEN       96   /* 32 chars for scalars; up to ~80 for 3x3 matrix rows  */
/* Matrix results kept as matrices, so they still scroll sideways. A matrix
 * entry takes at least 2 lines, so 4 cover a full screen; an older one
 * draws from its result text. */
#define MATRIX_RING_COUNT    4

/* ---- Types --------------------------------------------------------------- */
typedef struct {
    char    expression[MAX_EXPR_LEN];
    char    result[MAX_RESULT_LEN];     /* Scalar/error string; newline-separated rows for matrices */
    bool    has_matrix;                 /* True when this entry holds a matrix result */
    uint8_t matrix_ring_idx;            /* Ring slot index; valid iff has_matrix */
    uint8_t matrix_ring_gen;            /* Generation at that slot; mismatch = evicted */
    uint8_t matrix_rows_cache;          /* Cached row count; valid even after eviction */
    bool    output;                     /* A program's Disp output, not an entry: ENTER and
                                         * ENTRY never replay it */
} HistoryEntry_t;

/* ---- Lifecycle ----------------------------------------------------------- */
/** Zero all state.  Call once at startup or before each host-test group. */
void CalcHistory_Init(void);

/* ---- Commit / clear ------------------------------------------------------ */
/** Store a program's Disp output: @p left (a message) and @p right (a
 *  value) as a row of the screen that is not an entry. */
void CalcHistory_CommitOutput(const char *left, const char *right);
/** Store one expression+result pair.  Matrix ring fields are supplied by the
 *  caller (calculator_core.c owns the matrix ring). */
void CalcHistory_Commit(const char *expression, const char *result,
                        bool has_matrix, uint8_t ring_idx,
                        uint8_t ring_gen, uint8_t rows_cache);

/** Blank the home screen (CLEAR, ClrHome). The entries stay for ENTRY and
 *  recall: the TI-81 keeps the last entry after the screen is cleared. */
void CalcHistory_ClearScreen(void);

/* ---- Recall navigation --------------------------------------------------- */
/** Increment recall offset toward older entries (bounds-checked internally). */
void CalcHistory_RecallUp(void);
/** Decrement recall offset toward newer entries. */
void CalcHistory_RecallDown(void);

/* ---- Getters ------------------------------------------------------------- */
/** Commits so far, as a ring position: the newest entry is
 *  (count - 1) % HISTORY_LINE_COUNT. 0 only before the first commit. */
uint8_t CalcHistory_GetCount(void);
/** How many of the newest entries the home screen shows (0 after CLEAR). */
uint8_t CalcHistory_GetScreenCount(void);
int8_t  CalcHistory_GetRecallOffset(void);
void    CalcHistory_ResetRecallOffset(void);
/** Return a read-only pointer to the entry at slot @p idx. */
const HistoryEntry_t *CalcHistory_GetEntry(uint8_t idx);
/** Copy the expression for the current recall offset into @p buf. */
void CalcHistory_GetExprForRecall(char *buf, size_t len);

/* ---- Matrix scroll ------------------------------------------------------- */
void    CalcHistory_ResetMatrixScroll(void);
int8_t  CalcHistory_GetMatrixScrollFocus(void);
uint8_t CalcHistory_GetMatrixScrollOffset(void);
void    CalcHistory_SetMatrixScrollOffset(uint8_t offset);

/* ---- Display ------------------------------------------------------------- */
/** Register the display-refresh callback.  Call once during UI init (before
 *  the first CalcHistory_UpdateDisplay() call) with a pointer to the function
 *  that owns the private LVGL display-row objects. */
void CalcHistory_RegisterDisplayCallback(void (*cb)(void));

/** Refresh the history display rows by invoking the registered callback.
 *  Caller must hold the LVGL mutex. */
void CalcHistory_UpdateDisplay(void);

#endif /* APP_CALC_HISTORY_H */
