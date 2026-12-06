/**
 * @file    expr_util.h
 * @brief   UTF-8 helpers for expression text; editing is line_edit.h.
 *
 * All functions take explicit state parameters — no dependency on
 * LVGL, FreeRTOS, or HAL.  Suitable for host-side unit testing.
 */

#ifndef EXPR_UTIL_H
#define EXPR_UTIL_H

#include <stdint.h>
#include <stdbool.h>

/* MAX_EXPR_LEN is defined in app_common.h for builds that include it.
 * Provide a self-contained fallback so expr_util.h can be used standalone
 * in pure host-test builds that do not pull in the full app header chain. */
#ifndef MAX_EXPR_LEN
#define MAX_EXPR_LEN 96  /* Must match app_common.h */
#endif

/**
 * @brief Returns the byte length of the UTF-8 character starting at s[0].
 *        Returns 1 for ASCII or any continuation/invalid byte (never stalls).
 *        Returns 0 only at the null terminator.
 */
uint8_t ExprUtil_Utf8CharSize(const char *s);

/**
 * @brief Converts a byte offset to a glyph (character) index.
 *        Used to pass a glyph index to LVGL label APIs.
 */
uint32_t ExprUtil_Utf8ByteToGlyph(const char *s, uint32_t byte_idx);

#endif /* EXPR_UTIL_H */
