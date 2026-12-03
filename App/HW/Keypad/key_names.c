/**
 * @file    key_names.c
 * @brief   TI-81 keys by name (see key_names.h).
 */

#include <stdio.h>
#include <string.h>
#include "key_names.h"
#include "keypad_map.h"
#include "app_common.h"   /* Dispatch_HardwareKey, Calc_PressOn */

static const struct {
    const char *name;
    Token_t     token;
} k_names[] = {
    {"0", TOKEN_0},
    {"1", TOKEN_1},
    {"2", TOKEN_2},
    {"3", TOKEN_3},
    {"4", TOKEN_4},
    {"5", TOKEN_5},
    {"6", TOKEN_6},
    {"7", TOKEN_7},
    {"8", TOKEN_8},
    {"9", TOKEN_9},
    {".", TOKEN_DECIMAL},
    {"(-)", TOKEN_NEG},
    {"+", TOKEN_ADD},
    {"-", TOKEN_SUB},
    {"*", TOKEN_MULT},
    {"/", TOKEN_DIV},
    {"^", TOKEN_POWER},
    {"(", TOKEN_L_PAR},
    {")", TOKEN_R_PAR},
    {"x^2", TOKEN_SQUARE},
    {"x^-1", TOKEN_X_INV},
    {"SIN", TOKEN_SIN},
    {"COS", TOKEN_COS},
    {"TAN", TOKEN_TAN},
    {"LOG", TOKEN_LOG},
    {"LN", TOKEN_LN},
    {"EE", TOKEN_EE},
    {"STO", TOKEN_STO},
    {"ENTER", TOKEN_ENTER},
    {"CLEAR", TOKEN_CLEAR},
    {"DEL", TOKEN_DEL},
    {"INS", TOKEN_INS},
    {"2nd", TOKEN_2ND},
    {"ALPHA", TOKEN_ALPHA},
    {"X|T", TOKEN_X_T},
    {"MATH", TOKEN_MATH},
    {"MATRX", TOKEN_MATRX},
    {"PRGM", TOKEN_PRGM},
    {"VARS", TOKEN_VARS},
    {"MODE", TOKEN_MODE},
    {"Y=", TOKEN_Y_EQUALS},
    {"RANGE", TOKEN_RANGE},
    {"ZOOM", TOKEN_ZOOM},
    {"TRACE", TOKEN_TRACE},
    {"GRAPH", TOKEN_GRAPH},
    {"UP", TOKEN_UP},
    {"DOWN", TOKEN_DOWN},
    {"LEFT", TOKEN_LEFT},
    {"RIGHT", TOKEN_RIGHT},
};

uint8_t KeyNames_Find(const char *name)
{
    for (size_t i = 0; i < sizeof(k_names) / sizeof(k_names[0]); i++) {
        if (strcmp(k_names[i].name, name) != 0) continue;
        for (uint32_t id = 1; id < TI81_LookupTable_Size; id++)
            if (TI81_LookupTable[id].normal == (uint32_t)k_names[i].token) return (uint8_t)id;
    }
    return 0;
}

const char *KeyNames_PressAll(const char *keys, void (*after)(void))
{
    static char bad[16];
    const char *p = keys;
    while (*p != '\0') {
        while (*p == ' ')
            p++;
        size_t n = strcspn(p, " ");
        if (n == 0) break;
        char name[16];
        snprintf(name, sizeof(name), "%.*s", (int)n, p);
        p += n;
        if (strcmp(name, "ON") == 0) {             /* not in the key matrix */
            Calc_PressOn();
            if (after != NULL) after();
            continue;
        }
        uint8_t id = KeyNames_Find(name);
        if (id == 0) {
            snprintf(bad, sizeof(bad), "%s", name);
            return bad;
        }
        Dispatch_HardwareKey(id);
        if (after != NULL) after();
    }
    return NULL;
}
