/**
 * @file    fuzz_calc.c
 * @brief   Fuzz target: any byte string through the expression engine.
 *
 * Calc_Evaluate must return (no crash, hang, out-of-bounds access or
 * undefined behaviour) and its result must be either an error or a finite
 * number inside the TI-81's range that formats into the display buffer.
 */

#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "calc_engine.h"
#include "calc_store.h"
#include "calc_test_ctx.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 1 || size > 200) return 0;
    char expr[201];
    memcpy(expr, data + 1, size - 1);    /* first byte picks the modes */
    expr[size - 1] = '\0';

    /* Bit 0: ANS is the matrix [A] instead of 1.5. Bit 1: Degree mode.
     * Stores ("2->A", "1->[A](1,2)") run too, through CalcStore_Execute. */
    bool         ans_matrix = (data[0] & 1u) != 0;
    bool         degrees    = (data[0] & 2u) != 0;
    CalcResult_t r          = CalcStore_Execute(ctx_with(ans_matrix ? 0.0 : 1.5, ans_matrix, degrees), expr);

    if (r.error == CALC_OK && !r.has_matrix) {
        char out[32];
        Calc_FormatResult(CalcState_Get(), r.value, out, sizeof(out));
        size_t chars = 0;   /* characters, not bytes: a negation sign is 3 */
        for (const char *c = out; *c != '\0'; c++)
            chars += ((unsigned char)*c & 0xC0u) != 0x80u;
        if (!isfinite(r.value) || fabs(r.value) >= 1e100 ||
            chars > 16) {                 /* "-1.234567891E-99" is the widest */
            fprintf(stderr, "bad result for \"%s\" (mode %u): %.17g \"%s\"\n",
                    expr, data[0] & 3u, r.value, out);
            abort();
        }
    }
    return 0;
}
