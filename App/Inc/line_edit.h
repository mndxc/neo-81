/**
 * @file    line_edit.h
 * @brief   The one line editor every screen types into: typing, INS, DEL,
 *          CLEAR and LEFT/RIGHT, written once (guidebook p. 1-12, 1-13).
 *
 * A LineEdit_t is a view over the caller's own storage (an equation, a
 * matrix cell, a program line): the editor keeps the text where it always
 * did and keeps only its row navigation, ENTER and its after-edit hook.
 * No LVGL, HAL or RTOS: part of the core, tested on the host.
 *
 * Invariants kept by every LineEdit_* call: buf is NUL-terminated,
 * len == strlen(buf) < cap, cursor <= len and on a character boundary
 * (UTF-8, and [A]/[B]/[C] count as one character).
 */
#ifndef LINE_EDIT_H
#define LINE_EDIT_H

#include <stdbool.h>
#include <stdint.h>
#include "keypad_map.h"   /* Token_t */

typedef struct {
    char   *buf;      /**< the caller's storage */
    uint8_t cap;      /**< bytes in buf, including the NUL */
    uint8_t len;      /**< strlen(buf) */
    uint8_t cursor;   /**< byte offset of the cursor */
} LineEdit_t;

/** What a key may type. */
typedef enum {
    LE_TEXT_ANY,      /**< anything a key's text is (key_text.h) */
    LE_TEXT_NUMBER,   /**< digits and one '.' */
    LE_TEXT_NAME,     /**< letters, digits, '.' and θ (a program's name, p. 8-4) */
} LineEditText_t;

/** A number editor's line (RANGE, matrix, STAT data): 15 characters, the
 *  negation sign one of them; its buffer holds them with a 3-byte sign. */
#define LE_NUMBER_CHARS 15
#define LE_NUMBER_BUF   24

typedef struct {
    LineEditText_t text;
    const char    *x_t;        /**< what X|T types ("X" or "T"); NULL: not handled */
    uint8_t        max_chars;  /**< the most characters (not bytes) the line holds; 0: cap only */
} LineEditOptions_t;

/** What a key did. */
typedef enum {
    LE_IGNORED,    /**< not the editor's key, or the screen decides: LEFT at the
                        start, CLEAR on an empty line, keys that type nothing */
    LE_NOCHANGE,   /**< the editor's key, but nothing changed (DEL at the start, full line) */
    LE_MOVED,      /**< the cursor moved or its shape changed (INS); the text is the same */
    LE_EDITED,     /**< the text changed */
} LineEditResult_t;

/** View @p buf (NUL-terminated, @p cap bytes) with the cursor at its end. */
void LineEdit_Attach(LineEdit_t *le, char *buf, uint8_t cap);

/** One key: LEFT, RIGHT, DEL, INS, CLEAR, X|T and every key that types text.
 *  INS toggles *insert_mode. */
LineEditResult_t LineEdit_HandleKey(LineEdit_t *le, Token_t t,
                                    const LineEditOptions_t *opt, bool *insert_mode);

/** Type @p s at the cursor as a key does: one character follows insert_mode
 *  (overwrite or insert), longer text is inserted. False if it did not fit. */
bool LineEdit_Type(LineEdit_t *le, const char *s, bool insert_mode);

/** Insert @p s at the cursor whatever the mode (menus, STO).
 *  False if it did not fit. */
bool LineEdit_Insert(LineEdit_t *le, const char *s);

/** (-) in a number: remove the leading negation sign (CALC_SYM_NEG), or put one in front. The cursor
 *  stays on the same character. False if the line is full. */
bool LineEdit_ToggleSign(LineEdit_t *le);

/** Empty the line. */
void LineEdit_Clear(LineEdit_t *le);

/** Move the cursor one character; false if it was already at that end. */
bool LineEdit_Left(LineEdit_t *le);
bool LineEdit_Right(LineEdit_t *le);

/** Delete one character (DEL); false if there was none to delete. */
bool LineEdit_Delete(LineEdit_t *le);

#endif /* LINE_EDIT_H */
