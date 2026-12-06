/**
 * @file    line_edit.c
 * @brief   The shared line editor (see line_edit.h).
 */
#include "line_edit.h"
#include "expr_util.h"
#include "key_text.h"
#include <string.h>

void LineEdit_Attach(LineEdit_t *le, char *buf, uint8_t cap)
{
    le->buf    = buf;
    le->cap    = cap;
    le->len    = (uint8_t)strlen(buf);
    le->cursor = le->len;
}

bool LineEdit_Type(LineEdit_t *le, const char *s, bool insert_mode)
{
    if (s[0] == '\0') return false;
    if (s[1] != '\0') return LineEdit_Insert(le, s);
    uint8_t before = le->cursor;
    ExprUtil_InsertChar(le->buf, &le->len, &le->cursor, le->cap, insert_mode, s[0]);
    return le->cursor != before;
}

bool LineEdit_Insert(LineEdit_t *le, const char *s)
{
    uint8_t before = le->cursor;
    ExprUtil_InsertStr(le->buf, &le->len, &le->cursor, le->cap, s);
    return le->cursor != before;
}

void LineEdit_Clear(LineEdit_t *le)
{
    le->buf[0] = '\0';
    le->len    = 0;
    le->cursor = 0;
}

bool LineEdit_ToggleSign(LineEdit_t *le)
{
    if (le->buf[0] == '-') {
        memmove(le->buf, le->buf + 1, le->len);   /* the NUL too */
        le->len--;
        if (le->cursor > 0) le->cursor--;
        return true;
    }
    if (le->len + 1 >= le->cap) return false;
    memmove(le->buf + 1, le->buf, le->len + 1u);
    le->buf[0] = '-';
    le->len++;
    le->cursor++;
    return true;
}

bool LineEdit_Left(LineEdit_t *le)
{
    if (le->cursor == 0) return false;
    ExprUtil_MoveCursorLeft(le->buf, &le->cursor);
    return true;
}

bool LineEdit_Right(LineEdit_t *le)
{
    if (le->cursor >= le->len) return false;
    ExprUtil_MoveCursorRight(le->buf, le->len, &le->cursor);
    return true;
}

bool LineEdit_Delete(LineEdit_t *le)
{
    if (le->cursor == 0) return false;
    ExprUtil_DeleteAtCursor(le->buf, &le->len, &le->cursor);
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
