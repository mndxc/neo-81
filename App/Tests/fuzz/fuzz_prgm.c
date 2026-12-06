/**
 * @file    fuzz_prgm.c
 * @brief   Fuzz target: any byte string run as a program.
 *
 * The interpreter must finish, stop with an error or wait for input, never
 * crash. Inputs containing "Goto" are skipped: a backward Goto is a legal
 * infinite loop (the TI-81 runs it until ON is pressed).
 */

#include <stdint.h>
#include <string.h>
#include "prgm_exec.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void on_text(const char *line, const char *result)
{
    (void)line;
    (void)result;
}
static void        on_none(void) {}
static CalcError_t on_graph(void) { return CALC_OK; }

static const PrgmOutput_t k_out = {
    .disp_text   = on_text,
    .prog_done   = on_none,
    .clr_home    = on_none,
    .disp_graph  = on_graph,
    .show_home   = on_none,
    .input_ready = on_none,
    .input_graph = on_graph,
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static char body[PRGM_MAX_LINES * PRGM_MAX_LINE_LEN];
    if (size >= sizeof(body)) return 0;
    memcpy(body, data, size);
    body[size] = '\0';
    if (strstr(body, "Goto") != NULL) return 0;

    for (uint8_t s = 0; s < PRGM_MAX_PROGRAMS; s++)
        Prgm_ClearSlot(s);
    Prgm_ResetExecutionState();
    Prgm_SetOutput(&k_out);
    Prgm_SetName(0, "P");
    Prgm_SetBody(0, body);
    Prgm_RunStart(0);
    return 0;
}
