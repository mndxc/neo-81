/**
 * @file    calc_store.c
 * @brief   Store instructions, "value→dest" (see calc_store.h).
 */

#include <math.h>
#include <stdlib.h>   /* srand */
#include <string.h>
#include "calc_store.h"
#include "app_common.h"   /* MAX_EXPR_LEN */

typedef enum { DEST_VAR,
               DEST_MATRIX,
               DEST_ELEMENT,
               DEST_LIST,
               DEST_SYS,
               DEST_RAND } DestKind_t;

typedef struct {
    DestKind_t  kind;
    uint8_t     index;      /* VAR: 0..26; MATRIX, ELEMENT: 0..2; LIST: 0 {x}, 1 {y}; SYS: CalcSysVar_t */
    const char *subscript;  /* ELEMENT: "r,c)"; LIST: "n)" — the text after "(" */
} Dest_t;

static CalcResult_t error_at(CalcError_t error, size_t offset)
{
    CalcResult_t r;
    memset(&r, 0, sizeof(r));
    r.error        = error;
    r.error_offset = (uint16_t)offset;
    return r;
}

const char *CalcStore_Find(const char *text)
{
    const char *last = NULL;
    for (const char *p = text; (p = strstr(p, CALC_STORE_ARROW)) != NULL; p += strlen(CALC_STORE_ARROW))
        last = p;
    return last;
}

/* The destination after the arrow; false if it is not one. */
static bool parse_dest(const char *d, Dest_t *out)
{
    memset(out, 0, sizeof(*out));
    if (d[0] >= 'A' && d[0] <= 'Z' && d[1] == '\0') {
        out->kind  = DEST_VAR;
        out->index = (uint8_t)(d[0] - 'A');
        return true;
    }
    if (strcmp(d, "\xCE\xB8") == 0) {                 /* θ */
        out->kind  = DEST_VAR;
        out->index = CALC_VAR_THETA;
        return true;
    }
    if (d[0] == '[' && d[1] >= 'A' && d[1] <= 'C' && d[2] == ']') {
        out->index = (uint8_t)(d[1] - 'A');
        if (d[3] == '\0') {
            out->kind = DEST_MATRIX;
            return true;
        }
        if (d[3] == '(') {
            out->kind      = DEST_ELEMENT;
            out->subscript = d + 4;
            return true;
        }
        return false;
    }
    for (int i = 0; i < CALC_SYS_VAR_COUNT; i++)
        if (strcmp(d, Calc_SysVarName((CalcSysVar_t)i)) == 0) {
            out->kind  = DEST_SYS;
            out->index = (uint8_t)i;
            return true;
        }
    if (strcmp(d, "Rand") == 0) {   /* the seed (p. 2-8) */
        out->kind = DEST_RAND;
        return true;
    }
    if (d[0] == '{' && (d[1] == 'x' || d[1] == 'y') && d[2] == '}' && d[3] == '(') {
        out->kind      = DEST_LIST;
        out->index     = (d[1] == 'y') ? 1u : 0u;
        out->subscript = d + 4;
        return true;
    }
    return false;
}

/* Evaluate the subscripts in "a,b)" or "a)" (@p count of them) to whole
 * numbers. @p base is the subscript text's offset in the instruction. */
static CalcResult_t eval_subscripts(CalcContext_t *ctx, const char *text, size_t base,
                                    int count, int out[2])
{
    char        part[MAX_EXPR_LEN];
    const char *p = text;
    for (int i = 0; i < count; i++) {
        /* Up to the top-level ',' (between two) or the closing ')' (last). */
        int         depth = 0;
        const char *end   = p;
        for (; *end != '\0'; end++) {
            if (*end == '(') depth++;
            else if (*end == ')' && depth-- == 0) break;
            else if (*end == ',' && depth == 0) break;
        }
        bool last = (i == count - 1);
        if (*end != (last ? ')' : ',') || end == p || (last && end[1] != '\0') ||
            (size_t)(end - p) >= sizeof(part))
            return error_at(CALC_ERR_SYNTAX, base + (size_t)(end - text));
        memcpy(part, p, (size_t)(end - p));
        part[end - p] = '\0';

        CalcResult_t r = Calc_Evaluate(ctx, part);
        if (r.error != CALC_OK) {
            r.error_offset = (uint16_t)(r.error_offset + base + (size_t)(p - text));
            return r;
        }
        if (r.has_matrix) return error_at(CALC_ERR_MATRIX_OP, 0);
        if (r.value != floor(r.value) || r.value < 1.0 || r.value > 999.0)
            return error_at(CALC_ERR_INVALID, 0);
        out[i] = (int)r.value;
        p      = end + 1;
    }
    return error_at(CALC_OK, 0);
}

/* →Arow ... →Ccol: a whole number 1 to 6 (p. 6-11, B-6); the elements stay,
 * as on the edit screen. Dim{x} and the RANGE variables: the context's
 * sys_set, which checks the value. */
static CalcError_t store_sys_var(CalcContext_t *ctx, CalcSysVar_t v, double value)
{
    if (v < CALC_DIM_X) {
        if (value != floor(value) || value < 1.0 || value > CALC_MATRIX_MAX_DIM) return CALC_ERR_INVALID;
        CalcMatrix_t *m = &ctx->matrices[v / 2];
        if (v % 2 == 0) m->rows = (uint8_t)value;
        else m->cols = (uint8_t)value;
        return CALC_OK;
    }
    return ctx->sys_set != NULL ? ctx->sys_set(v, value) : CALC_ERR_SYNTAX;
}

CalcResult_t CalcStore_Execute(CalcContext_t *ctx, const char *text)
{
    const char *arrow = CalcStore_Find(text);
    if (arrow == NULL) return Calc_Evaluate(ctx, text);

    size_t dest_at = (size_t)(arrow - text) + strlen(CALC_STORE_ARROW);
    Dest_t dest;
    if (arrow == text || !parse_dest(text + dest_at, &dest))
        return error_at(CALC_ERR_SYNTAX, (arrow == text) ? 0 : dest_at);

    char value_text[MAX_EXPR_LEN];
    if ((size_t)(arrow - text) >= sizeof(value_text)) return error_at(CALC_ERR_OVERFLOW, 0);
    memcpy(value_text, text, (size_t)(arrow - text));
    value_text[arrow - text] = '\0';

    CalcResult_t value = Calc_Evaluate(ctx, value_text);
    if (value.error != CALC_OK) return value;

    int sub[2] = {0, 0};
    if (dest.kind == DEST_ELEMENT || dest.kind == DEST_LIST) {
        size_t       sub_at = dest_at + 4;
        CalcResult_t s      = eval_subscripts(ctx, dest.subscript, sub_at,
                                              dest.kind == DEST_ELEMENT ? 2 : 1, sub);
        if (s.error != CALC_OK) return s;
    }
    if (value.has_matrix && dest.kind != DEST_MATRIX) return error_at(CALC_ERR_MATRIX_OP, 0);

    switch (dest.kind) {
    case DEST_VAR:
        ctx->vars[dest.index] = value.value;
        break;

    case DEST_MATRIX: {
        CalcMatrix_t *m = &ctx->matrices[dest.index];
        if (value.has_matrix) {
            *m = ctx->matrices[value.matrix_idx];
        } else {
            if (m->rows == 0 || m->cols == 0) return error_at(CALC_ERR_INVALID, 0);
            for (uint8_t r = 0; r < m->rows; r++)
                for (uint8_t c = 0; c < m->cols; c++)
                    m->data[r][c] = value.value;
        }
        value.has_matrix = true;
        value.matrix_idx = dest.index;
        break;
    }

    case DEST_ELEMENT: {
        CalcMatrix_t *m = &ctx->matrices[dest.index];
        if (sub[0] > m->rows || sub[1] > m->cols) return error_at(CALC_ERR_INVALID, 0);
        m->data[sub[0] - 1][sub[1] - 1] = value.value;
        break;
    }

    case DEST_LIST:
        if (ctx->stat_set == NULL || !ctx->stat_set(dest.index == 1, sub[0], value.value))
            return error_at(CALC_ERR_INVALID, 0);
        break;

    case DEST_SYS: {
        CalcError_t e = store_sys_var(ctx, (CalcSysVar_t)dest.index, value.value);
        if (e != CALC_OK) return error_at(e, 0);
        break;
    }

    case DEST_RAND:
        /* the seed's integer part; 0 is the factory seed, as RESET sets it
         * (p. 2-8, ui_reset.c) */
        srand((unsigned)fmod(fabs(trunc(value.value)), 4294967296.0));
        break;
    }
    return value;
}
