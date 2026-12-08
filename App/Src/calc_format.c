/**
 * @file    calc_format.c
 * @brief   Results as the TI-81 shows them (Normal, Sci, Eng, Fix; guidebook
 *          p. 1-15) and the error names.
 */

#include "calc_engine_internal.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>

/* Post-processes a C scientific-notation string (e.g. "1.234568e+04") into
 * TI-81 style: uppercase E, no leading zeros in exponent, no '+' sign.
 * Operates in-place; buf_len guards the re-written exponent digits. */
static void fix_sci_exponent(char *buf, size_t buf_len)
{
    char *e = strchr(buf, 'e');
    if (e == NULL) return;
    *e         = 'E';
    char *p    = e + 1;
    int   sign = 1;
    if (*p == '+') {
        p++;
    } else if (*p == '-') {
        sign = -1;
        p++;
    }
    int exp_val = atoi(p) * sign;
    snprintf(e + 1, buf_len - (size_t)(e + 1 - buf), "%d", exp_val);
}

/* Trims trailing zeros (and bare decimal point) from a decimal string in-place. */
static void trim_trailing_zeros(char *buf)
{
    char *dot = strchr(buf, '.');
    if (dot == NULL) return;
    char *end = buf + strlen(buf) - 1;
    while (end > dot && *end == '0')
        *end-- = '\0';
    if (*end == '.') *end = '\0';
}

/* TI-81 drops the leading zero of a fraction: "0.5" -> ".5", "-0.5" -> "-.5". */
static void drop_leading_zero(char *buf)
{
    char *p = (buf[0] == '-') ? buf + 1 : buf;
    if (p[0] == '0' && p[1] == '.') memmove(p, p + 1, strlen(p + 1) + 1);
}

/* Scientific notation: one digit before the point. fix_decimals < 0 means
 * Float (10 significant digits, trailing zeros trimmed). */
static void format_sci(double value, int fix_decimals, char *buf, size_t buf_len)
{
    int  dec = (fix_decimals >= 0) ? fix_decimals : CALC_DISPLAY_DIGITS - 1;
    char tmp[40];
    snprintf(tmp, sizeof(tmp), "%.*e", dec, value);
    char *e = strchr(tmp, 'e');
    if (e == NULL) {   /* inf/NaN: callers turn those into ERROR 01 first */
        snprintf(buf, buf_len, "%s", tmp);
        return;
    }
    char exponent[8];
    snprintf(exponent, sizeof(exponent), "%s", e);
    *e = '\0';
    if (fix_decimals < 0) trim_trailing_zeros(tmp);
    snprintf(buf, buf_len, "%s%s", tmp, exponent);
    fix_sci_exponent(buf, buf_len);
}

/* Engineering notation: exponent a multiple of 3, 1–3 digits before the point. */
static void format_eng(double value, int fix_decimals, char *buf, size_t buf_len)
{
    /* Round to the displayed digits first, so 999.9999999999 becomes 1E3, not 1000E0. */
    char tmp[40];
    snprintf(tmp, sizeof(tmp), "%.*e", CALC_DISPLAY_DIGITS - 1, value);
    int    exp10      = atoi(strchr(tmp, 'e') + 1);
    int    eng_exp    = exp10 - (((exp10 % 3) + 3) % 3);
    double mantissa   = value / pow(10.0, eng_exp);
    int    int_digits = exp10 - eng_exp + 1;
    int    dec        = (fix_decimals >= 0) ? fix_decimals : CALC_DISPLAY_DIGITS - int_digits;
    snprintf(tmp, sizeof(tmp), "%.*f", dec, mantissa);
    if (fix_decimals < 0) trim_trailing_zeros(tmp);
    drop_leading_zero(tmp);
    snprintf(buf, buf_len, "%sE%d", tmp, eng_exp);
}

void Calc_ShowNegSigns(char *buf, size_t buf_len)
{
    size_t ns = strlen(CALC_SYM_NEG);
    for (char *m = strchr(buf, '-'); m != NULL; m = strchr(m + ns, '-')) {
        size_t tail = strlen(m + 1) + 1;   /* with the NUL */
        if ((size_t)(m - buf) + ns + tail > buf_len) {
            *m = '\0';
            return;
        }
        memmove(m + ns, m + 1, tail);
        memcpy(m, CALC_SYM_NEG, ns);
    }
}

double Calc_NumberTextValue(const char *s)
{
    char   text[40];
    size_t n = 0, ns = strlen(CALC_SYM_NEG);
    while (*s != '\0' && n < sizeof(text) - 1) {
        if (strncmp(s, CALC_SYM_NEG, ns) == 0) {
            text[n++] = '-';
            s += ns;
        } else {
            text[n++] = *s++;
        }
    }
    text[n] = '\0';
    return strtod(text, NULL);
}

void Calc_NumberTextToExpr(char *buf, size_t buf_len)
{
    size_t ee = strlen(CALC_SYM_EE);
    for (char *e = strchr(buf, 'E'); e != NULL; e = strchr(e + ee, 'E')) {
        size_t tail = strlen(e + 1) + 1;   /* with the NUL */
        if ((size_t)(e - buf) + ee + tail > buf_len) {
            *e = '\0';   /* no room: drop the exponent and what follows */
            return;
        }
        memmove(e + ee, e + 1, tail);
        memcpy(e, CALC_SYM_EE, ee);
    }
}

/**
 * @brief Format a number for display, following the MODE settings
 *        (guidebook p. 1-15).
 *
 * Normal: up to 10 significant digits, no leading zero before the point
 *         (".5"). Switches to Sci for that result when the value needs more
 *         than 10 digits before the point or |value| < .001.
 * Sci:    one digit before the point, "1.23456764E3".
 * Eng:    exponent a multiple of 3, "12.34567E3".
 * Float shows up to 10 significant digits with trailing zeros trimmed;
 * Fix N shows exactly N decimals in all three formats.
 */
static void format_result(const CalcContext_t *ctx, double value, char *buf, uint8_t buf_len)
{
    int fix_decimals = (ctx->decimal_mode > 0) ? (int)ctx->decimal_mode - 1 : -1;

    if (value == 0.0 || !isfinite(value)) {   /* -0 shows as 0; inf/NaN never reach here (ERROR 01) */
        snprintf(buf, buf_len, "0");
        return;
    }
    if (ctx->notation == 1) {
        format_sci(value, fix_decimals, buf, buf_len);
        return;
    }
    if (ctx->notation == 2) {
        format_eng(value, fix_decimals, buf, buf_len);
        return;
    }

    /* Normal: find the decimal exponent after rounding to 10 significant digits. */
    char tmp[40];
    snprintf(tmp, sizeof(tmp), "%.*e", CALC_DISPLAY_DIGITS - 1, value);
    int exp10 = atoi(strchr(tmp, 'e') + 1);
    if (exp10 >= CALC_DISPLAY_DIGITS || fabs(value) < CALC_SCI_LO) {
        format_sci(value, fix_decimals, buf, buf_len);
        return;
    }

    if (fix_decimals < 0) {
        snprintf(tmp, sizeof(tmp), "%.*f", CALC_DISPLAY_DIGITS - 1 - exp10, value);
        trim_trailing_zeros(tmp);
    } else {
        snprintf(tmp, sizeof(tmp), "%.*f", fix_decimals, value);
    }
    if (strcmp(tmp, "-0") == 0) snprintf(tmp, sizeof(tmp), "0");   /* -0.0001 in Fix 0 */
    drop_leading_zero(tmp);
    snprintf(buf, buf_len, "%s", tmp);
}

void Calc_FormatResult(const CalcContext_t *ctx, double value, char *buf, uint8_t buf_len)
{
    format_result(ctx, value, buf, buf_len);
    Calc_ShowNegSigns(buf, buf_len);
}

void Calc_FormatCell(const CalcContext_t *ctx, double value, char *buf, uint8_t buf_len)
{
    Calc_FormatResult(ctx, value, buf, buf_len);
    size_t i = 0;   /* past CALC_CELL_CHARS characters: lead bytes, not continuations */
    for (int chars = 0; buf[i] != '\0'; i++)
        if (((unsigned char)buf[i] & 0xC0u) != 0x80u && chars++ == CALC_CELL_CHARS) break;
    buf[i] = '\0';
}

/*---------------------------------------------------------------------------
 * CalcResult_t string formatting — no ANS side-effect
 *--------------------------------------------------------------------------*/

void Calc_FormatResultStr(const CalcContext_t *ctx, const CalcResult_t *r, char *buf, int buf_size)
{
    memset(buf, 0, (size_t)buf_size);
    if (r->error != CALC_OK) {
        strncpy(buf, r->error_msg, (size_t)(buf_size - 1));
        buf[buf_size - 1] = '\0';
        return;
    }
    if (r->has_matrix) {
        const CalcMatrix_t *m   = &ctx->matrices[r->matrix_idx];
        int                 pos = 0;
        for (int row = 0; row < (int)m->rows && pos < buf_size - 2; row++) {
            if (row > 0 && pos < buf_size - 1) buf[pos++] = '\n';
            if (pos < buf_size - 1) buf[pos++] = '[';
            for (int col = 0; col < (int)m->cols; col++) {
                char cell[CALC_CELL_BUF];
                Calc_FormatCell(ctx, m->data[row][col], cell, sizeof(cell));
                if (col > 0 && pos < buf_size - 1) buf[pos++] = ' ';
                int cl = (int)strlen(cell);
                if (pos + cl < buf_size - 1) {
                    memcpy(&buf[pos], cell, (size_t)cl);
                    pos += cl;
                }
            }
            if (pos < buf_size - 1) buf[pos++] = ']';
        }
        buf[pos] = '\0';
    } else {
        Calc_FormatResult(ctx, r->value, buf, (uint8_t)buf_size);
    }
}

/*---------------------------------------------------------------------------
 * Error string API
 *--------------------------------------------------------------------------*/

const char *Calc_GetErrorString(CalcError_t err)
{
    switch (err) {
    case CALC_OK: return "";
    case CALC_ERR_RESULT_OVERFLOW: return "ERROR 01 MATH";
    case CALC_ERR_DIV_ZERO: return "ERROR 02 MATH";
    case CALC_ERR_IMAGINARY: return "ERROR 03 MATH";
    case CALC_ERR_DOMAIN: return "ERROR 04 MATH";
    case CALC_ERR_MATRIX_OP: return "ERROR 05 MATH";
    case CALC_ERR_SYNTAX: return "ERROR 06 SYNTAX";
    case CALC_ERR_OVERFLOW: return "ERROR 07 MEMORY";
    case CALC_ERR_UNDEFINED: return "ERROR 08 MEMORY";
    case CALC_ERR_RANGE: return "ERROR 11 RANGE";
    case CALC_ERR_ZOOM: return "ERROR 12 ZOOM";
    case CALC_ERR_BREAK: return "ERROR 13 BREAK";
    case CALC_ERR_PRGM_NO_LABEL: return "ERROR 14 PRGM";
    case CALC_ERR_PRGM_NESTING: return "ERROR 15 PRGM";
    case CALC_ERR_INVALID: return "ERROR 16 INVALID";
    case CALC_ERR_STAT: return "ERROR 18 INVALID";
    default: return "ERROR";
    }
}
