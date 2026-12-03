/**
 * @file    sim_keys.c
 * @brief   PC keyboard → TI-81 key presses.
 *
 * Characters you can type (digits, + - * / ^ ( ) . and letters) press the
 * matching TI-81 key; letters and , " ? and space go through ALPHA. The
 * other keys are below. Each press goes through Process_Hardware_Key(),
 * exactly as a key on the real keypad does.
 */

#include <stdio.h>
#include <string.h>
#include "sim_keys.h"
#include "app_common.h"     /* Process_Hardware_Key */
#include "keypad_map.h"

extern const KeyDefinition_t TI81_LookupTable[];
extern const uint32_t        TI81_LookupTable_Size;

/* The physical key whose unshifted (layer 0) or ALPHA (layer 2) token is t. */
static uint8_t key_for(Token_t t, int layer)
{
    for (uint32_t id = 1; id < TI81_LookupTable_Size; id++) {
        const KeyDefinition_t *k = &TI81_LookupTable[id];
        Token_t on_key = (layer == 0) ? k->normal : k->alpha;
        if (on_key == t) return (uint8_t)id;
    }
    return 0;
}

static void press(Token_t t)
{
    uint8_t id = key_for(t, 0);
    if (id != 0) Process_Hardware_Key(id);
}

static void press_alpha(Token_t t)
{
    uint8_t id = key_for(t, 2);
    if (id == 0) return;
    press(TOKEN_ALPHA);
    Process_Hardware_Key(id);
}

static const struct { SDL_Keycode key; Token_t token; const char *help; } k_keys[] = {
    { SDLK_RETURN,    TOKEN_ENTER,    "Return    ENTER" },
    { SDLK_KP_ENTER,  TOKEN_ENTER,    NULL },
    { SDLK_BACKSPACE, TOKEN_DEL,      "Backspace DEL" },
    { SDLK_DELETE,    TOKEN_DEL,      NULL },
    { SDLK_INSERT,    TOKEN_INS,      "Insert    INS" },
    { SDLK_ESCAPE,    TOKEN_CLEAR,    "Esc       CLEAR" },
    { SDLK_TAB,       TOKEN_2ND,      "Tab       2nd" },
    { SDLK_LALT,      TOKEN_ALPHA,    "Alt       ALPHA" },
    { SDLK_UP,        TOKEN_UP,       NULL },
    { SDLK_DOWN,      TOKEN_DOWN,     NULL },
    { SDLK_LEFT,      TOKEN_LEFT,     NULL },
    { SDLK_RIGHT,     TOKEN_RIGHT,    NULL },
    { SDLK_F1,        TOKEN_Y_EQUALS, "F1-F5     Y= RANGE ZOOM TRACE GRAPH" },
    { SDLK_F2,        TOKEN_RANGE,    NULL },
    { SDLK_F3,        TOKEN_ZOOM,     NULL },
    { SDLK_F4,        TOKEN_TRACE,    NULL },
    { SDLK_F5,        TOKEN_GRAPH,    NULL },
    { SDLK_F6,        TOKEN_MATH,     "F6-F10    MATH MATRX PRGM VARS MODE" },
    { SDLK_F7,        TOKEN_MATRX,    NULL },
    { SDLK_F8,        TOKEN_PRGM,     NULL },
    { SDLK_F9,        TOKEN_VARS,     NULL },
    { SDLK_F10,       TOKEN_MODE,     NULL },
};

/* Ctrl + letter: the function keys. */
static const struct { char letter; Token_t token; } k_ctrl[] = {
    { 's', TOKEN_SIN },    { 'c', TOKEN_COS },   { 't', TOKEN_TAN },
    { 'l', TOKEN_LOG },    { 'n', TOKEN_LN },    { 'q', TOKEN_SQUARE },
    { 'i', TOKEN_X_INV },  { 'e', TOKEN_EE },    { 'x', TOKEN_X_T },
    { 'r', TOKEN_STO },    { 'm', TOKEN_NEG },
};

static void handle_char(char c)
{
    static const struct { char c; Token_t token; } k_chars[] = {
        { '0', TOKEN_0 }, { '1', TOKEN_1 }, { '2', TOKEN_2 }, { '3', TOKEN_3 },
        { '4', TOKEN_4 }, { '5', TOKEN_5 }, { '6', TOKEN_6 }, { '7', TOKEN_7 },
        { '8', TOKEN_8 }, { '9', TOKEN_9 }, { '.', TOKEN_DECIMAL },
        { '+', TOKEN_ADD }, { '-', TOKEN_SUB }, { '*', TOKEN_MULT }, { '/', TOKEN_DIV },
        { '^', TOKEN_POWER }, { '(', TOKEN_L_PAR }, { ')', TOKEN_R_PAR }, { '~', TOKEN_NEG },
    };
    for (size_t i = 0; i < sizeof(k_chars) / sizeof(k_chars[0]); i++)
        if (k_chars[i].c == c) { press(k_chars[i].token); return; }
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if (c >= 'A' && c <= 'Z') { press_alpha((Token_t)(TOKEN_A + (c - 'A'))); return; }
    if (c == ' ')  press_alpha(TOKEN_SPACE);
    if (c == ',')  press_alpha(TOKEN_COMMA);
    if (c == '"')  press_alpha(TOKEN_QUOTES);
    if (c == '?')  press_alpha(TOKEN_QSTN_M);
}

void SimKeys_Handle(const SDL_Event *e)
{
    if (e->type == SDL_TEXTINPUT) {
        for (const char *p = e->text.text; *p != '\0'; p++) handle_char(*p);
        return;
    }
    if (e->type != SDL_KEYDOWN) return;
    SDL_Keycode key = e->key.keysym.sym;
    if (e->key.keysym.mod & KMOD_CTRL) {
        for (size_t i = 0; i < sizeof(k_ctrl) / sizeof(k_ctrl[0]); i++)
            if (key == (SDL_Keycode)k_ctrl[i].letter) { press(k_ctrl[i].token); return; }
        return;
    }
    for (size_t i = 0; i < sizeof(k_keys) / sizeof(k_keys[0]); i++)
        if (k_keys[i].key == key) { press(k_keys[i].token); return; }
}

bool SimKeys_PressNamed(const char *name)
{
    static const struct { const char *name; Token_t token; } k_named[] = {
        { "ENTER", TOKEN_ENTER }, { "CLEAR", TOKEN_CLEAR }, { "DEL", TOKEN_DEL },
        { "INS", TOKEN_INS },     { "2nd", TOKEN_2ND },     { "ALPHA", TOKEN_ALPHA },
        { "UP", TOKEN_UP },       { "DOWN", TOKEN_DOWN },   { "LEFT", TOKEN_LEFT },
        { "RIGHT", TOKEN_RIGHT }, { "Y=", TOKEN_Y_EQUALS }, { "RANGE", TOKEN_RANGE },
        { "ZOOM", TOKEN_ZOOM },   { "TRACE", TOKEN_TRACE }, { "GRAPH", TOKEN_GRAPH },
        { "MATH", TOKEN_MATH },   { "MATRX", TOKEN_MATRX }, { "PRGM", TOKEN_PRGM },
        { "VARS", TOKEN_VARS },   { "MODE", TOKEN_MODE },   { "SIN", TOKEN_SIN },
        { "COS", TOKEN_COS },     { "TAN", TOKEN_TAN },     { "LOG", TOKEN_LOG },
        { "LN", TOKEN_LN },       { "x^2", TOKEN_SQUARE },  { "x^-1", TOKEN_X_INV },
        { "EE", TOKEN_EE },       { "X|T", TOKEN_X_T },     { "STO", TOKEN_STO },
        { "(-)", TOKEN_NEG },
    };
    for (size_t i = 0; i < sizeof(k_named) / sizeof(k_named[0]); i++)
        if (strcmp(k_named[i].name, name) == 0) { press(k_named[i].token); return true; }
    if (name[0] != '\0' && name[1] == '\0') { handle_char(name[0]); return true; }
    return false;
}

void SimKeys_PrintHelp(void)
{
    printf("Neo-81 simulator keys\n"
           "  Type digits, + - * / ^ ( ) . and letters (letters go through ALPHA)\n"
           "  ~         (-)\n");
    for (size_t i = 0; i < sizeof(k_keys) / sizeof(k_keys[0]); i++)
        if (k_keys[i].help != NULL) printf("  %s\n", k_keys[i].help);
    printf("  Ctrl+     s SIN  c COS  t TAN  l LOG  n LN  q x\xC2\xB2  i x\xE2\x81\xBB\xC2\xB9"
           "  e EE  x X|T  r STO  m (-)\n");
}
