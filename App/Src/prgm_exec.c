/**
 * @file    prgm_exec.c
 * @brief   Program storage (PLATFORM_STORE_PROGRAMS save/load) and execution engine
 *          (Prgm_RunStart, Prgm_RunLoop, prgm_execute_line).
 *
 * Mirrors persist.c in structure.  All routines that touch FLASH carry
 * __attribute__((section(".RamFunc"))) so they execute from RAM during
 * the AHB bus stall on this single-bank STM32F429.
 *
 * g_prgm_store lives in normal .bss (main RAM).  Prgm_Init() zeros it
 * then loads from FLASH, so no startup-copy dependency exists.
 */

#include "prgm_exec.h"
#include "crc32.h"
#include "platform.h"
#include "calc_history.h"
#include "calc_engine.h"
#include "calc_state.h"
#include "calc_store.h"
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

/*---------------------------------------------------------------------------
 * Output callback table, set by Prgm_SetOutput: the firmware's comes from
 * ui_prgm.c. All executor I/O goes through s_out.
 *---------------------------------------------------------------------------*/
static const PrgmOutput_t *s_out = NULL;

void Prgm_SetOutput(const PrgmOutput_t *out) { s_out = out; }

/*---------------------------------------------------------------------------
 * Global store — placed in CCMRAM (64 KB, CPU-only, 0% used elsewhere).
 * At 19280 B the store fits easily; CCMRAM cannot be used for DMA but
 * g_prgm_store is only ever touched by the CPU (CalcCoreTask / Prgm_Save).
 *---------------------------------------------------------------------------*/

ProgramStore_t g_prgm_store PLATFORM_FAST_RAM;

/*---------------------------------------------------------------------------
 * Static write buffer — also in CCMRAM so it does not burden main RAM.
 *---------------------------------------------------------------------------*/

static ProgramFlashBlock_t s_prgm_flash_buf PLATFORM_FAST_RAM;

/*---------------------------------------------------------------------------
 * Internal helpers
 *---------------------------------------------------------------------------*/

static uint32_t prgm_checksum(const ProgramFlashBlock_t *b)
{
    return Crc32_Compute(b, offsetof(ProgramFlashBlock_t, checksum));
}

/*---------------------------------------------------------------------------
 * Public API
 *---------------------------------------------------------------------------*/

void Prgm_Init(void)
{
    memset(&g_prgm_store, 0, sizeof(g_prgm_store));
    Prgm_Load();
}

bool Prgm_Save(void)
{
    /* Build block into the static RAM buffer */
    memcpy(&s_prgm_flash_buf.store, &g_prgm_store, sizeof(g_prgm_store));
    s_prgm_flash_buf.magic    = PRGM_MAGIC;
    s_prgm_flash_buf.version  = PRGM_VERSION;
    s_prgm_flash_buf.checksum = prgm_checksum(&s_prgm_flash_buf);

    return Platform_StoreWrite(PLATFORM_STORE_PROGRAMS, &s_prgm_flash_buf,
                               sizeof(s_prgm_flash_buf));
}

bool Prgm_Load(void)
{
    const ProgramFlashBlock_t *f = Platform_StoreRead(PLATFORM_STORE_PROGRAMS);

    if (f->magic != PRGM_MAGIC) return false;
    if (f->version != PRGM_VERSION) return false;
    if (prgm_checksum(f) != f->checksum) return false;

    memcpy(&g_prgm_store, &f->store, sizeof(g_prgm_store));
    return true;
}

/*---------------------------------------------------------------------------
 * Store accessor API
 *---------------------------------------------------------------------------*/

const char *Prgm_GetName(uint8_t slot)
{
    return g_prgm_store.names[slot];
}

const char *Prgm_GetBody(uint8_t slot)
{
    return g_prgm_store.bodies[slot];
}

bool Prgm_IsSlotOccupied(uint8_t slot)
{
    return g_prgm_store.names[slot][0] != '\0';
}

void Prgm_SetName(uint8_t slot, const char *name)
{
    strncpy(g_prgm_store.names[slot], name, PRGM_NAME_BYTE_LEN);
    g_prgm_store.names[slot][PRGM_NAME_BYTE_LEN] = '\0';
}

void Prgm_AppendLine(uint8_t slot, const char *line)
{
    char  *body     = g_prgm_store.bodies[slot];
    size_t used     = strlen(body);
    size_t line_len = strlen(line);
    /* need room for optional newline + line + NUL */
    size_t need = (used > 0 ? 1u : 0u) + line_len + 1u;
    if (used + need > (size_t)PRGM_BODY_LEN) return;
    if (used > 0) body[used++] = '\n';
    memcpy(body + used, line, line_len);
    body[used + line_len] = '\0';
}

void Prgm_SetBody(uint8_t slot, const char *body)
{
    strncpy(g_prgm_store.bodies[slot], body, PRGM_BODY_LEN - 1);
    g_prgm_store.bodies[slot][PRGM_BODY_LEN - 1] = '\0';
}

void Prgm_SlotId(uint8_t slot, char *out)
{
    if (slot <= 8) {
        out[0] = (char)('1' + slot);
        out[1] = '\0';
    } else if (slot == 9) {
        out[0] = '0';
        out[1] = '\0';
    } else if (slot <= 35) {
        out[0] = (char)('A' + (slot - 10));
        out[1] = '\0';
    } else {
        out[0] = '\xCE';
        out[1] = '\xB8';
        out[2] = '\0';
    } /* θ U+03B8 */
}

void Prgm_ClearSlot(uint8_t slot)
{
    memset(g_prgm_store.names[slot], 0, PRGM_NAME_LEN + 1);
    memset(g_prgm_store.bodies[slot], 0, PRGM_BODY_LEN);
}

/*---------------------------------------------------------------------------
 * PRGM executor
 *---------------------------------------------------------------------------*/

/* Executor-private limits and types */
#define PRGM_CALL_DEPTH 10   /* nested prgm calls; the 11th is ERROR 15 (guidebook p. B-5) */

typedef struct {
    uint8_t  idx;       /**< caller program index in g_prgm_store */
    uint16_t pc;        /**< return address (line after the prgm call) */
} CallFrame_t;

/* Execution-exclusive state variables */
static CallFrame_t prgm_call_stack[PRGM_CALL_DEPTH];
static uint8_t     prgm_call_top      = 0;
static uint8_t     prgm_run_idx       = 0;   /* program index being executed */
static uint16_t    prgm_run_pc        = 0;   /* current line 0-based */
static uint8_t     prgm_run_num_lines = 0;   /* total lines in running program */
/* The running program's lines: its own copy, not the editor's. */
static char          s_run_lines[PRGM_MAX_LINES][PRGM_MAX_LINE_LEN] PLATFORM_FAST_RAM;
static bool          prgm_run_active    = false;
static bool          prgm_waiting_input = false; /* true when paused at Pause/Input/Prompt */
static char          prgm_input_var[8]  = "";   /* Input's variable name; "" for Pause */
static uint16_t      prgm_run_line      = 0;    /* the line being executed, for errors */
static volatile bool prgm_running       = false; /* RunStart until the end; read by the ON ISR */
static volatile bool prgm_break         = false; /* ON pressed: set by the keypad task */

/* Errors stop the program and show the error screen (guidebook p. 1-26):
 * "Calculations stop and an error message with a menu displays immediately." */
static CalcError_t prgm_error        = CALC_OK;
static uint16_t    prgm_error_offset = 0;   /* the byte of the line, for Goto */

static void prgm_fail_at(CalcError_t err, uint16_t offset)
{
    if (prgm_error == CALC_OK) {
        prgm_error        = err;
        prgm_error_offset = offset;
    }
    prgm_run_active    = false;
    prgm_waiting_input = false;
}

static void prgm_fail(CalcError_t err) { prgm_fail_at(err, 0); }

/* An expression's error, at its byte in a line where the expression starts
 * @p skip bytes in ("If " is 3): only a syntax error has a position. */
static void prgm_fail_expr(const CalcResult_t *r, uint16_t skip)
{
    prgm_fail_at(r->error, r->error == CALC_ERR_SYNTAX ? (uint16_t)(r->error_offset + skip) : 0);
}

uint8_t Prgm_SplitLines(const char *body, char lines[PRGM_MAX_LINES][PRGM_MAX_LINE_LEN])
{
    memset(lines, 0, sizeof(char[PRGM_MAX_LINES][PRGM_MAX_LINE_LEN]));
    uint8_t     n = 0;
    const char *p = body;
    while (*p && n < PRGM_MAX_LINES) {
        const char *nl  = strchr(p, '\n');
        size_t      len = nl ? (size_t)(nl - p) : strlen(p);
        if (len >= PRGM_MAX_LINE_LEN) len = PRGM_MAX_LINE_LEN - 1;
        memcpy(lines[n], p, len);
        n++;
        if (!nl) break;
        p = nl + 1;
    }
    return n > 0 ? n : 1;   /* an empty program is one empty line */
}

static void load_program(uint8_t idx)
{
    prgm_run_num_lines = Prgm_SplitLines(Prgm_GetBody(idx), s_run_lines);
}


/*---------------------------------------------------------------------------
 * Slot lookup helper — used by cmd_prgm_call and TOKEN_ENTER in calculator_core.c
 *---------------------------------------------------------------------------*/

/**
 * @brief Find a program slot by slot-ID string (e.g. "1","A") or user name.
 * @return 0-based slot index, or -1 if not found.
 */
int8_t Prgm_LookupSlot(const char *id)
{
    if (!id || id[0] == '\0') return -1;
    for (uint8_t i = 0; i < PRGM_MAX_PROGRAMS; i++) {
        /* Match by user name first */
        if (g_prgm_store.names[i][0] != '\0' &&
            strcmp(g_prgm_store.names[i], id) == 0)
            return (int8_t)i;
        /* Match by canonical slot ID string */
        char slot_id[3];
        Prgm_SlotId(i, slot_id);
        if (strcmp(slot_id, id) == 0)
            return (int8_t)i;
    }
    return -1;
}

bool Prgm_IsCall(const char *line)
{
    return strncmp(line, "Prgm", 4) == 0 || strncmp(line, "prgm", 4) == 0;
}

int8_t Prgm_CallTarget(const char *line)
{
    if (strncmp(line, "prgm", 4) == 0) return Prgm_LookupSlot(line + 4);   /* old form */
    if (strncmp(line, "Prgm", 4) != 0) return -1;
    for (uint8_t i = 0; i < PRGM_MAX_PROGRAMS; i++) {   /* by number only: titles may change */
        char slot_id[3];
        Prgm_SlotId(i, slot_id);
        if (strcmp(slot_id, line + 4) == 0) return (int8_t)i;
    }
    return -1;
}

/*---------------------------------------------------------------------------
 * Command handler type and dispatch table
 *---------------------------------------------------------------------------*/

typedef void (*CmdHandler_t)(const char *line, uint16_t ln);

typedef struct {
    const char  *prefix;  /* match string */
    uint8_t      len;     /* strlen(prefix) */
    bool         exact;   /* true: strcmp; false: strncmp */
    CmdHandler_t handler;
} CmdEntry_t;

/*---------------------------------------------------------------------------
 * Individual command handlers — one per PRGM command type.
 * Each receives the full line and the 0-based line index ln.
 * prgm_run_pc is already ln+1 when the handler is called.
 *
 * Structured comment format used by scripts/check_sync.sh:
 *   CMD: <token>  — must match the prefix string in cmd_table[] exactly
 *   Syntax:       — as entered by the user
 *   Effect:       — what the command does at runtime
 *---------------------------------------------------------------------------*/

/* CMD: Lbl
 * Syntax: Lbl <A-Z|0-9>
 * Effect: No-op during sequential execution; marks a jump target for Goto. */
static void cmd_lbl(const char *line, uint16_t ln)
{
    (void)line;
    (void)ln; /* no-op during sequential execution */
}

/* CMD: Goto
 * Syntax: Goto <A-Z|0-9>
 * Effect: Scans program lines for a matching Lbl; sets PC to that line.
 *         Halts execution if label is not found. */
static void cmd_goto(const char *line, uint16_t ln)
{
    (void)ln;
    char lbl = line[5]; /* single-character label only */
    if (lbl == '\0') {
        prgm_fail(CALC_ERR_SYNTAX);
        return;
    }
    for (uint16_t i = 0; i < (uint16_t)prgm_run_num_lines; i++) {
        if (strncmp(s_run_lines[i], "Lbl ", 4) == 0 &&
            s_run_lines[i][4] == lbl) {
            prgm_run_pc = i + 1;
            return;
        }
    }
    prgm_fail(CALC_ERR_PRGM_NO_LABEL);   /* ERROR 14 */
}

/* CMD: If
 * Syntax: If <expr>
 * Effect: Evaluates <expr>; if zero, skips the immediately following
 *         line (single-line If — no Then/Else/End block). */
static void cmd_if(const char *line, uint16_t ln)
{
    (void)ln;
    CalcResult_t r = Calc_Evaluate(CalcState_Get(), line + 3);
    if (r.error != CALC_OK) {
        prgm_fail_expr(&r, 3);
        return;
    }
    if (r.has_matrix) {
        prgm_fail(CALC_ERR_MATRIX_OP);
        return;
    }
    if (r.value == 0.0)
        prgm_run_pc++; /* single-line If: skip one statement */
}


/** Shared arg parser for IS>( and DS<(: extracts variable and threshold string. */
static bool parse_incdec_args(const char *line, int prefix_len,
                              char *var_out, char *val_buf)
{
    const char *args = line + prefix_len;
    if (args[0] < 'A' || args[0] > 'Z' || args[1] != ',') return false;
    *var_out          = args[0];
    const char *rest  = args + 2;
    int         depth = 0, j = 0;
    for (const char *p = rest; *p && j < MAX_EXPR_LEN - 1; p++) {
        if (*p == '(' || *p == '[') depth++;
        else if (*p == ']') {
            if (depth > 0) depth--;
        } else if (*p == ')') {
            if (depth == 0) break;
            depth--;
        }
        val_buf[j++] = *p;
    }
    val_buf[j] = '\0';
    return j > 0;
}

/* IS>( and DS<(: step <var> by @p step, then skip the next line when it has
 * passed <expr> (above it for IS>, below it for DS<). */
static void incdec_skip(const char *line, uint16_t ln, double step)
{
    char var, val_buf[MAX_EXPR_LEN];
    if (!parse_incdec_args(line, 4, &var, val_buf)) {
        prgm_fail(CALC_ERR_SYNTAX);
        return;
    }
    CalcResult_t r = Calc_Evaluate(CalcState_Get(), val_buf);
    if (r.error != CALC_OK) {
        prgm_fail(r.error);
        return;
    }
    if (r.has_matrix) {
        prgm_fail(CALC_ERR_MATRIX_OP);
        return;
    }
    double *v = &CalcState_Get()->vars[var - 'A'];
    *v += step;
    if (step > 0 ? *v > r.value : *v < r.value)
        prgm_run_pc = ln + 2; /* skip next line */
}

/* CMD: IS>(
 * Syntax: IS>(<var>,<expr>)
 * Effect: Increments <var> by 1; if the new value > <expr>, skips the next line. */
static void cmd_is_gt(const char *line, uint16_t ln) { incdec_skip(line, ln, +1.0); }

/* CMD: DS<(
 * Syntax: DS<(<var>,<expr>)
 * Effect: Decrements <var> by 1; if the new value < <expr>, skips the next line. */
static void cmd_ds_lt(const char *line, uint16_t ln) { incdec_skip(line, ln, -1.0); }


/* CMD: End
 * Syntax: End
 * Effect: In a subroutine, returns control to the calling program (pops the
 *         call frame).  At the top level, terminates the program (like Stop).
 *         Guidebook p. 8-11. */
static void cmd_end(const char *line, uint16_t ln)
{
    (void)line;
    (void)ln;
    /* Exhaust current program's line counter; Prgm_RunLoop() will then either
     * pop the call stack (subroutine return) or finalize execution (top level). */
    prgm_run_pc = prgm_run_num_lines;
}

/* CMD: Pause
 * Syntax: Pause
 * Effect: Suspends execution; waits for the user to press ENTER before
 *         continuing. Sets prgm_waiting_input with no target variable. */
static void cmd_pause(const char *line, uint16_t ln)
{
    (void)line;
    (void)ln;
    prgm_waiting_input = true;
    prgm_input_var[0]  = '\0';
}

/* CMD: Stop
 * Syntax: Stop
 * Effect: Terminates program execution immediately; returns to normal mode. */
static void cmd_stop(const char *line, uint16_t ln)
{
    (void)line;
    (void)ln;
    prgm_run_active = false;
}


/* CMD: Prgm
 * Syntax: Prgm<ID> (1-9, 0, A-Z, θ); the old prgm<TITLE|ID> still runs
 * Effect: Pushes current PC/index onto the call stack and begins executing
 *         the named program; returns here at its end (guidebook p. 8-14).
 *         An 11th nested call is ERROR 15. An empty slot is an empty program. */
static void cmd_prgm_call(const char *line, uint16_t ln)
{
    (void)ln;
    int8_t idx = Prgm_CallTarget(line);
    if (idx < 0) {
        prgm_fail(CALC_ERR_SYNTAX);
        return;
    }   /* not a program name */
    if (prgm_call_top >= PRGM_CALL_DEPTH) {
        prgm_fail(CALC_ERR_PRGM_NESTING);
        return;
    }
    prgm_call_stack[prgm_call_top].idx = prgm_run_idx;
    prgm_call_stack[prgm_call_top].pc  = prgm_run_pc;
    prgm_call_top++;
    prgm_run_idx = (uint8_t)idx;
    load_program((uint8_t)idx);
    prgm_run_pc = 0;
}

/* CMD: ClrHome
 * Syntax: ClrHome
 * Effect: Clears the history display; resets history_count and recall offset. */
static void cmd_clrhome(const char *line, uint16_t ln)
{
    (void)line;
    (void)ln;
    CalcHistory_ClearScreen();
    if (s_out) s_out->clr_home();
}

/* CMD: DispHome
 * Syntax: DispHome
 * Effect: Switches the display to the home (calculator) screen. */
static void cmd_disphome(const char *line, uint16_t ln)
{
    (void)line;
    (void)ln;
    if (s_out) s_out->show_home();
}

/* CMD: DispGraph
 * Syntax: DispGraph
 * Effect: Renders the current graph and switches to the graph screen.
 *         Waits 20 ms for DefaultTask to flush before rendering. */
static void cmd_dispgraph(const char *line, uint16_t ln)
{
    (void)line;
    (void)ln;
    CalcError_t err = s_out ? s_out->disp_graph() : CALC_OK;
    if (err != CALC_OK) prgm_fail(err);
}


/* CMD: Disp
 * Syntax: Disp "<string>"  |  Disp <expr>  |  Disp <var>
 * Effect: String literal → left-aligned in expression row.
 *         Expression/variable → evaluated and right-aligned in result row;
 *         also updates ANS. Appends one history entry and refreshes display. */
static void cmd_disp(const char *line, uint16_t ln)
{
    (void)ln;
    const char *arg = line + 5;
    if (*arg == '"') {
        /* String literal: left-aligned in expression row */
        const char *s   = arg + 1;
        const char *end = strchr(s, '"');
        size_t      len = end ? (size_t)(end - s) : strlen(s);
        if (len >= (size_t)(MAX_EXPR_LEN - 1)) len = (size_t)(MAX_EXPR_LEN - 2);
        char disp_expr[MAX_EXPR_LEN];
        memcpy(disp_expr, s, len);
        disp_expr[len] = '\0';
        if (s_out) s_out->disp_text(disp_expr, "");
    } else {
        /* Variable or expression: right-aligned in result row */
        char         disp_buf[MAX_RESULT_LEN];
        CalcResult_t r = Calc_Evaluate(CalcState_Get(), arg);
        if (r.error != CALC_OK) {
            prgm_fail(r.error);
            return;
        }
        Calc_FormatResultStr(CalcState_Get(), &r, disp_buf, MAX_RESULT_LEN);
        if (s_out) s_out->disp_text("", disp_buf);
    }
}

/* CMD: Input
 * Syntax: Input         (no argument) or Input <variable>
 * Effect (no arg):  Activates the graph free-moving cursor; CalcState_Get()->vars X
 *                   and Y are updated as the cursor moves; execution resumes
 *                   when ENTER is pressed (guidebook p. 8-13).
 * Effect (with var): Displays "?" prompt, clears the expression buffer, and
 *                   suspends execution waiting for a value followed by ENTER.
 *                   The value is stored to the variable as →variable stores
 *                   it: a letter, θ, or a RANGE variable such as Xmin (p. 8-13,
 *                   9-16). */
static void cmd_input(const char *line, uint16_t ln)
{
    (void)ln;
    const char *arg = line + 5;
    while (*arg == ' ')
        arg++;
    snprintf(prgm_input_var, sizeof prgm_input_var, "%s", arg);
    if (prgm_input_var[0] == '\0') {
        /* No-argument form: graph-exploration mode */
        prgm_waiting_input = true;
        CalcError_t err    = (s_out && s_out->input_graph) ? s_out->input_graph() : CALC_OK;
        if (err != CALC_OK) prgm_fail(err);
        return;
    }
    /* Variable-argument form: text input */
    if (s_out) s_out->disp_text("?", "");
    prgm_waiting_input = true;
    if (s_out) s_out->input_ready();
}


/*---------------------------------------------------------------------------
 * PRGM MODE — NUMBER tab handlers
 * Each sets a display/angle mode by calling the same API used by ui_mode.c.
 *---------------------------------------------------------------------------*/

/* CMD: Norm
 * Syntax: Norm
 * Effect: Sets Normal (auto) display notation. */
static void cmd_norm(const char *line, uint16_t ln)
{
    (void)line;
    (void)ln;
    CalcState_Get()->notation = 0;
}

/* CMD: Sci
 * Syntax: Sci
 * Effect: Sets Scientific display notation. */
static void cmd_sci(const char *line, uint16_t ln)
{
    (void)line;
    (void)ln;
    CalcState_Get()->notation = 1;
}

/* CMD: Eng
 * Syntax: Eng
 * Effect: Sets Engineering display notation. */
static void cmd_eng(const char *line, uint16_t ln)
{
    (void)line;
    (void)ln;
    CalcState_Get()->notation = 2;
}

/* CMD: Fix
 * Syntax: Fix <0-9>
 * Effect: Sets Fixed decimal display with the given number of decimal places.
 *         Decimal mode 1 = Fix 0, 2 = Fix 1, …, 10 = Fix 9. */
static void cmd_fix(const char *line, uint16_t ln)
{
    (void)ln;
    const char *arg = line + 4; /* "Fix " is 4 chars */
    if (*arg >= '0' && *arg <= '9')
        CalcState_Get()->decimal_mode = (uint8_t)(*arg - '0') + 1u;
}

/* CMD: Float
 * Syntax: Float
 * Effect: Sets Floating (auto) decimal display. */
static void cmd_float(const char *line, uint16_t ln)
{
    (void)line;
    (void)ln;
    CalcState_Get()->decimal_mode = 0;
}

/* CMD: Rad
 * Syntax: Rad
 * Effect: Sets Radian angle mode. */
static void cmd_rad(const char *line, uint16_t ln)
{
    (void)line;
    (void)ln;
    CalcState_Get()->degrees = false;
}

/* CMD: Deg
 * Syntax: Deg
 * Effect: Sets Degree angle mode. */
static void cmd_deg(const char *line, uint16_t ln)
{
    (void)line;
    (void)ln;
    CalcState_Get()->degrees = true;
}

/*---------------------------------------------------------------------------
 * PRGM MODE — GRAPH tab handlers (guidebook p. 8-18)
 * The graph settings belong to the UI: each goes out through graph_mode.
 *---------------------------------------------------------------------------*/

static void set_graph(PrgmGraphSetting_t setting, bool on)
{
    if (s_out && s_out->graph_mode) s_out->graph_mode(setting, on);
}

/* CMD: Function
 * Syntax: Function
 * Effect: Switches to Function (Y=) graphing mode. */
static void cmd_function(const char *line, uint16_t ln)
{
    (void)line;
    (void)ln;
    set_graph(PRGM_GRAPH_PARAM, false);
}

/* CMD: Param
 * Syntax: Param
 * Effect: Switches to Parametric graphing mode. */
static void cmd_param(const char *line, uint16_t ln)
{
    (void)line;
    (void)ln;
    set_graph(PRGM_GRAPH_PARAM, true);
}

/* CMD: Connected
 * Syntax: Connected
 * Effect: Sets Connected (line segment) graph style. */
static void cmd_connected(const char *line, uint16_t ln)
{
    (void)line;
    (void)ln;
    set_graph(PRGM_GRAPH_CONNECTED, true);
}

/* CMD: Dot
 * Syntax: Dot
 * Effect: Sets Dot (pixel only) graph style. */
static void cmd_dot(const char *line, uint16_t ln)
{
    (void)line;
    (void)ln;
    set_graph(PRGM_GRAPH_CONNECTED, false);
}

/* CMD: Sequence
 * Syntax: Sequence
 * Effect: Sets Sequential plotting (one equation at a time). */
static void cmd_sequence(const char *line, uint16_t ln)
{
    (void)line;
    (void)ln;
    set_graph(PRGM_GRAPH_SEQUENTIAL, true);
}

/* CMD: Simul
 * Syntax: Simul
 * Effect: Sets Simultaneous plotting (all equations advance together). */
static void cmd_simul(const char *line, uint16_t ln)
{
    (void)line;
    (void)ln;
    set_graph(PRGM_GRAPH_SEQUENTIAL, false);
}

/* CMD: Grid Off
 * Syntax: Grid Off
 * Effect: Disables graph grid dots. */
static void cmd_grid_off(const char *line, uint16_t ln)
{
    (void)line;
    (void)ln;
    set_graph(PRGM_GRAPH_GRID, false);
}

/* CMD: Grid On
 * Syntax: Grid On
 * Effect: Enables graph grid dots. */
static void cmd_grid_on(const char *line, uint16_t ln)
{
    (void)line;
    (void)ln;
    set_graph(PRGM_GRAPH_GRID, true);
}

/* CMD: Rect
 * Syntax: Rect
 * Effect: Sets Rectangular (X/Y) coordinate display at graph cursor. */
static void cmd_rect(const char *line, uint16_t ln)
{
    (void)line;
    (void)ln;
    set_graph(PRGM_GRAPH_POLAR, false);
}

/* CMD: Polar
 * Syntax: Polar
 * Effect: Sets Polar (R/θ) coordinate display at graph cursor. */
static void cmd_polar(const char *line, uint16_t ln)
{
    (void)line;
    (void)ln;
    set_graph(PRGM_GRAPH_POLAR, true);
}

/*---------------------------------------------------------------------------
 * Dispatch table — ordered by frequency for a minor linear-scan benefit.
 * STO (strstr pattern) and general expression (fallback) are handled after
 * the table loop in prgm_execute_line.
 *---------------------------------------------------------------------------*/

static const CmdEntry_t cmd_table[] = {
    {"If ", 3, false, cmd_if},
    {"Disp ", 5, false, cmd_disp},
    {"End", 3, true, cmd_end},
    {"Goto ", 5, false, cmd_goto},
    {"Lbl ", 4, false, cmd_lbl},
    {"IS>(", 4, false, cmd_is_gt},
    {"DS<(", 4, false, cmd_ds_lt},
    {"Pause", 5, true, cmd_pause},
    {"Stop", 4, true, cmd_stop},
    {"Prgm", 4, false, cmd_prgm_call},
    {"prgm", 4, false, cmd_prgm_call},   /* saved before 2026-12-06: prgm<TITLE> */
    {"ClrHome", 7, true, cmd_clrhome},
    {"DispHome", 8, true, cmd_disphome},
    {"DispGraph", 9, true, cmd_dispgraph},
    {"Input ", 6, false, cmd_input},
    {"Input", 5, true, cmd_input},   /* no argument, its space deleted */
    /* PRGM MODE — NUMBER tab */
    {"Norm", 4, true, cmd_norm},
    {"Sci", 3, true, cmd_sci},
    {"Eng", 3, true, cmd_eng},
    {"Fix ", 4, false, cmd_fix},
    {"Float", 5, true, cmd_float},
    {"Rad", 3, true, cmd_rad},
    {"Deg", 3, true, cmd_deg},
    /* PRGM MODE — GRAPH tab */
    {"Function", 8, true, cmd_function},
    {"Param", 5, true, cmd_param},
    {"Connected", 9, true, cmd_connected},
    {"Dot", 3, true, cmd_dot},
    {"Sequence", 8, true, cmd_sequence},
    {"Simul", 5, true, cmd_simul},
    {"Grid Off", 8, true, cmd_grid_off},
    {"Grid On", 7, true, cmd_grid_on},
    {"Rect", 4, true, cmd_rect},
    {"Polar", 5, true, cmd_polar},
};

/** Execute the program line at index @p ln. prgm_run_pc is already ln+1. */
static void prgm_execute_line(uint16_t ln)
{
    const char *line = s_run_lines[ln];
    if (line[0] == '\0') return;   /* a blank line (":" in the editor) does nothing */

    for (size_t i = 0; i < sizeof(cmd_table) / sizeof(cmd_table[0]); i++) {
        const CmdEntry_t *e     = &cmd_table[i];
        bool              match = e->exact ? (strcmp(line, e->prefix) == 0)
                                           : (strncmp(line, e->prefix, e->len) == 0);
        if (match) {
            e->handler(line, ln);
            return;
        }
    }

    /* A DRAW, STAT or Y-VARS ON/OFF instruction: any Home screen
     * instruction runs in a program (p. 8-4). */
    if (s_out && s_out->instruction) {
        CalcError_t err;
        if (s_out->instruction(line, &err)) {
            if (err != CALC_OK) prgm_fail(err);
            return;
        }
    }

    /* An expression or a store ("expr->dest", calc_store.c): evaluate, update ANS. */
    {
        CalcResult_t r = CalcStore_Execute(CalcState_Get(), line);
        if (r.error != CALC_OK) prgm_fail_expr(&r, 0);
        else if (!r.has_matrix) CalcState_SetAnsValue(r.value);
        else CalcState_SetAnsMatrix((uint8_t)r.matrix_idx);
    }
}

/* The program starts or ends: the flag for the ON ISR, then the UI. */
static void set_running(bool on)
{
    prgm_running = on;
    if (s_out && s_out->running) s_out->running(on);
}

/** Main synchronous execution loop.  Runs lines from prgm_run_pc until a
 *  pause point or end of program.  Re-entered via PrgmUi_HandleRunningKey on
 *  ENTER after Pause/Input/Prompt. */
bool Prgm_OnPressed(void)
{
    if (!prgm_running) return true;
    prgm_break = true;
    return prgm_waiting_input;
}

void Prgm_Break(void)
{
    prgm_break = false;
    prgm_fail(CALC_ERR_BREAK);
    Prgm_RunLoop();   /* reports the error */
}

/* The program stopped with an error: show it, with the line for Goto. */
static void report_error(void)
{
    CalcError_t err = prgm_error;
    prgm_error      = CALC_OK;
    prgm_break      = false;
    prgm_call_top   = 0;
    set_running(false);
    if (s_out && s_out->error) s_out->error(err, prgm_run_idx, prgm_run_line, prgm_error_offset);
}

static void run_lines(void)
{
    if (prgm_error == CALC_OK) prgm_run_active = true;

restart:
    while (prgm_run_pc < (uint16_t)prgm_run_num_lines && prgm_run_active && !prgm_waiting_input) {
        if (prgm_break) {
            prgm_break = false;
            prgm_fail(CALC_ERR_BREAK);
            break;
        }
        uint16_t ln   = prgm_run_pc++;
        prgm_run_line = ln;
        prgm_execute_line(ln);
        /* Yield so the keypad task can send ON (a break) and the display can
         * show Disp output: an endless program must not starve either. */
        Platform_Delay(0);
    }

    if (prgm_error != CALC_OK) {
        report_error();
        return;
    }

    if (prgm_waiting_input)
        return;  /* Pause/Input/Prompt: still running, wait for the user */

    if (!prgm_run_active) {
        /* Stop/Return/Goto-abort: program ended before last line */
        set_running(false);
        if (s_out) s_out->prog_done();
        return;
    }

    /* End of lines — implicit return from subroutine if call stack not empty */
    if (prgm_call_top > 0) {
        prgm_call_top--;
        prgm_run_idx = prgm_call_stack[prgm_call_top].idx;
        prgm_run_pc  = prgm_call_stack[prgm_call_top].pc;
        load_program(prgm_run_idx);
        goto restart;
    }

    /* Program done */
    prgm_run_active = false;
    set_running(false);
    if (s_out) s_out->prog_done();
}

/* The busy indicator is on while lines run: off once the program has
 * ended, stopped on an error, or waits for a key. */
static void set_busy(bool on)
{
    if (s_out && s_out->busy) s_out->busy(on);
}

void Prgm_RunLoop(void)
{
    set_busy(true);
    run_lines();
    set_busy(false);
}

/** Initialise executor state and start running program @p idx. */
void Prgm_RunStart(uint8_t idx)
{
    prgm_run_idx       = idx;
    prgm_run_pc        = 0;
    prgm_call_top      = 0;
    prgm_run_active    = false;
    prgm_waiting_input = false;
    prgm_input_var[0]  = '\0';
    prgm_error         = CALC_OK;
    prgm_break         = false;
    load_program(idx);
    set_running(true);
    if (s_out) s_out->show_home();
    Prgm_RunLoop();
}


void Prgm_ResetExecutionState(void)
{
    prgm_error         = CALC_OK;
    prgm_break         = false;
    prgm_run_active    = false;
    prgm_waiting_input = false;
    prgm_input_var[0]  = '\0';
    prgm_call_top      = 0;
    prgm_running       = false;
}

bool        Prgm_IsRunning(void) { return prgm_running; }
bool        Prgm_IsWaitingInput(void) { return prgm_waiting_input; }
const char *Prgm_GetInputVar(void) { return prgm_input_var; }
void        Prgm_ClearInputWait(void)
{
    prgm_waiting_input = false;
    prgm_input_var[0]  = '\0';
}

/* A non-exact entry i matches by prefix, so it would hide a later entry j
 * whose name starts with it. Returns the first hidden command's name. */
const char *Prgm_CmdTableShadowed(void)
{
    size_t n = sizeof(cmd_table) / sizeof(cmd_table[0]);
    for (size_t i = 0; i < n; i++) {
        if (cmd_table[i].exact) continue;
        for (size_t j = i + 1; j < n; j++)
            if (strncmp(cmd_table[j].prefix, cmd_table[i].prefix, cmd_table[i].len) == 0)
                return cmd_table[j].prefix;
    }
    return NULL;
}
