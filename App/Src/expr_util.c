/**
 * @file    expr_util.c
 * @brief   UTF-8 helpers for expression text (no LVGL/HAL/RTOS). Editing is
 *          the shared line editor, line_edit.c.
 *
 * All state is passed explicitly so these functions can be tested on host
 * without any embedded dependencies.
 */

#include "expr_util.h"
#include <string.h>

uint8_t ExprUtil_Utf8CharSize(const char *s)
{
    uint8_t c = (uint8_t)s[0];
    if (c == 0) return 0;
    if (c < 0x80) return 1;   /* ASCII */
    if (c < 0xC0) return 1;   /* Continuation byte — skip safely */
    if (c < 0xE0) return 2;   /* 2-byte sequence (e.g. U+00C0–U+07FF) */
    if (c < 0xF0) return 3;   /* 3-byte sequence (e.g. √ U+221A, ↑ U+2191) */
    return 4;                   /* 4-byte sequence */
}

uint32_t ExprUtil_Utf8ByteToGlyph(const char *s, uint32_t byte_idx)
{
    uint32_t glyph = 0;
    uint32_t i     = 0;
    while (i < byte_idx && s[i] != '\0') {
        uint8_t sz = ExprUtil_Utf8CharSize(&s[i]);
        i += sz;
        glyph++;
    }
    return glyph;
}
