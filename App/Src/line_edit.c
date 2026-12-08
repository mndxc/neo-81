/**
 * @file    line_edit.c
 * @brief   The shared line editor (see line_edit.h).
 */
#include "line_edit.h"
#include "expr_util.h"
#include "key_text.h"
#include "calc_engine.h"   /* CALC_SYM_NEG */
#include <string.h>

void LineEdit_Attach(LineEdit_t *le, char *buf, uint8_t cap)
{
    le->buf    = buf;
    le->cap    = cap;
    le->len    = (uint8_t)strlen(buf);
    le->cursor = le->len;
}

/* Bytes in the character or symbol at pos (0 at the end). */
static uint8_t unit_at(const LineEdit_t *le, uint8_t pos)
{
    if (pos >= le->len) return 0;
    uint8_t n = KeyText_TokenAt(le->buf, pos);
    return n ? n : ExprUtil_Utf8CharSize(&le->buf[pos]);
}

/* Bytes in the character or symbol that ends at pos (0 at the start). */
static uint8_t unit_before(const LineEdit_t *le, uint8_t pos)
{
    if (pos == 0) return 0;
    uint8_t n = KeyText_TokenBefore(le->buf, pos);
    if (n) return n;
    uint8_t start = (uint8_t)(pos - 1);
    while (start > 0 && ((uint8_t)le->buf[start] & 0xC0) == 0x80)
        start--;   /* UTF-8 */
    return (uint8_t)(pos - start);
}

/* Replace the @p old_n bytes at the cursor with @p s; the cursor goes after
 * it. False, and nothing changes, if the result would not fit. */
static bool replace_at_cursor(LineEdit_t *le, uint8_t old_n, const char *s)
{
    size_t n = strlen(s);
    if ((size_t)le->len - old_n + n >= le->cap) return false;
    char *at = le->buf + le->cursor;
    memmove(at + n, at + old_n, (size_t)(le->len - le->cursor - old_n) + 1u);   /* the NUL too */
    memcpy(at, s, n);
    le->len    = (uint8_t)(le->len - old_n + n);
    le->cursor = (uint8_t)(le->cursor + n);
    return true;
}

bool LineEdit_Type(LineEdit_t *le, const char *s, bool insert_mode)
{
    if (s[0] == '\0') return false;
    return replace_at_cursor(le, insert_mode ? 0 : unit_at(le, le->cursor), s);
}

bool LineEdit_Insert(LineEdit_t *le, const char *s)
{
    return replace_at_cursor(le, 0, s);
}

void LineEdit_Clear(LineEdit_t *le)
{
    le->buf[0] = '\0';
    le->len    = 0;
    le->cursor = 0;
}

bool LineEdit_ToggleSign(LineEdit_t *le)
{
    uint8_t cursor = le->cursor;
    uint8_t ns     = (uint8_t)strlen(CALC_SYM_NEG);
    bool    neg    = strncmp(le->buf, CALC_SYM_NEG, ns) == 0;
    le->cursor     = 0;
    if (!replace_at_cursor(le, neg ? ns : 0, neg ? "" : CALC_SYM_NEG)) {
        le->cursor = cursor;
        return false;
    }
    le->cursor = neg ? (uint8_t)(cursor >= ns ? cursor - ns : 0) : (uint8_t)(cursor + ns);
    return true;
}

bool LineEdit_Left(LineEdit_t *le)
{
    uint8_t n  = unit_before(le, le->cursor);
    le->cursor = (uint8_t)(le->cursor - n);
    return n != 0;
}

bool LineEdit_Right(LineEdit_t *le)
{
    uint8_t n  = unit_at(le, le->cursor);
    le->cursor = (uint8_t)(le->cursor + n);
    return n != 0;
}

bool LineEdit_Delete(LineEdit_t *le)
{
    uint8_t n = unit_at(le, le->cursor);
    if (n == 0) return false;
    uint8_t cursor = le->cursor;
    replace_at_cursor(le, n, "");
    le->cursor = cursor;
    return true;
}

/* The text key t types under opt, or NULL if it types nothing here. */
static const char *key_text(const LineEdit_t *le, Token_t t, const LineEditOptions_t *opt)
{
    const char *s = (t == TOKEN_X_T) ? opt->x_t : KeyText_Insert(t);
    if (s == NULL || opt->text == LE_TEXT_ANY) return s;
    if (s[0] >= '0' && s[0] <= '9' && s[1] == '\0') return s;
    if (opt->text == LE_TEXT_NAME) {
        bool letter = s[0] >= 'A' && s[0] <= 'Z' && s[1] == '\0';
        return (letter || strcmp(s, ".") == 0 || t == TOKEN_THETA) ? s : NULL;
    }
    if (s[0] == '.' && s[1] == '\0') return strchr(le->buf, '.') ? "" : s;   /* one '.' */
    return NULL;
}

/* True if typing at the cursor would add a character to a line already
 * holding opt->max_chars (typing over one doesn't). */
static bool line_full(const LineEdit_t *le, const LineEditOptions_t *opt, bool insert_mode)
{
    if (opt->max_chars == 0) return false;
    if (!insert_mode && le->cursor < le->len) return false;
    return ExprUtil_Utf8ByteToGlyph(le->buf, le->len) >= opt->max_chars;
}

LineEditResult_t LineEdit_HandleKey(LineEdit_t *le, Token_t t,
                                    const LineEditOptions_t *opt, bool *insert_mode)
{
    switch (t) {
    case TOKEN_LEFT: return LineEdit_Left(le) ? LE_MOVED : LE_IGNORED;
    case TOKEN_RIGHT: return LineEdit_Right(le) ? LE_MOVED : LE_NOCHANGE;
    case TOKEN_INS:
        *insert_mode = !*insert_mode;
        return LE_MOVED;
    case TOKEN_DEL: return LineEdit_Delete(le) ? LE_EDITED : LE_NOCHANGE;
    case TOKEN_CLEAR:
        if (le->len == 0) return LE_IGNORED;
        LineEdit_Clear(le);
        return LE_EDITED;
    default: break;
    }
    const char *s = key_text(le, t, opt);
    if (s == NULL) return LE_IGNORED;
    if (line_full(le, opt, *insert_mode)) return LE_NOCHANGE;
    return LineEdit_Type(le, s, *insert_mode) ? LE_EDITED : LE_NOCHANGE;
}
