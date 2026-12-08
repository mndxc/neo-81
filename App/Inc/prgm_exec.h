/**
 * @file    prgm_exec.h
 * @brief   Program storage, persistence, and execution for the TI-81 PRGM system.
 *
 * Provides 37 fixed program slots matching original TI-81 capacity.
 * Slot identifiers: 1–9, 0, A–Z, θ (indices 0–36).
 * A slot is occupied when names[slot][0] != '\0'.
 * Programs are named up to PRGM_NAME_LEN characters (A–Z, 0–9, θ, '.') and stored
 * as null-terminated, newline-delimited text bodies in PRGM_BODY_LEN bytes.
 *
 * The store is saved in its own region, PLATFORM_STORE_PROGRAMS, apart from
 * the rest of the saved state (persist.c).
 */

#ifndef PRGM_EXEC_H
#define PRGM_EXEC_H

#include <stdint.h>
#include <stdbool.h>
#include "calc_engine.h"   /* CalcError_t */

/*---------------------------------------------------------------------------
 * Limits and layout
 *---------------------------------------------------------------------------*/

#define PRGM_MAX_PROGRAMS  37          /**< Fixed slots: 1–9,0,A–Z,θ (TI-81) */
#define PRGM_NAME_LEN      8          /**< Max program name glyphs (no null) */
#define PRGM_NAME_BYTE_LEN (PRGM_NAME_LEN * 2) /**< Max name buffer bytes (θ = 2 UTF-8 bytes) */
#define PRGM_BODY_LEN      512          /**< Max program body bytes incl null */

/* Editor / execution shared working buffer limits */
#define PRGM_MAX_LINES    64           /**< Max lines in one program */
#define PRGM_MAX_LINE_LEN 48           /**< Max chars per line (incl null) */

/*---------------------------------------------------------------------------
 * Saved block identity (PLATFORM_STORE_PROGRAMS)
 *---------------------------------------------------------------------------*/

#define PRGM_MAGIC   0xCA1C512EU   /**< "calc p12e" — unique from persist */
#define PRGM_VERSION 4U            /**< v4: [(-)] is CALC_SYM_NEG (v3: CRC-32 checksum) */

/*---------------------------------------------------------------------------
 * Data structures
 *---------------------------------------------------------------------------*/

/**
 * @brief In-RAM program store.  Loaded on boot, modified during edit,
 *        saved on 2nd+ON.
 *
 * Fixed 37 slots (1–9, 0, A–Z, θ).  A slot is occupied when names[slot][0]
 * is non-zero.  Bodies are stored as raw text with '\n' line separators.
 * Control-flow keywords (If, Disp, etc.) are stored as plain ASCII strings
 * inserted by the CTL / I/O sub-menus in the editor.
 */
typedef struct {
    char    names[PRGM_MAX_PROGRAMS][PRGM_NAME_BYTE_LEN + 1]; /**< Null-terminated names (UTF-8) */
    char    bodies[PRGM_MAX_PROGRAMS][PRGM_BODY_LEN];         /**< '\n'-delimited line text      */
    uint8_t _pad[3];  /**< Word-align: 37*529=19573 → +3 = 19576 B */
} ProgramStore_t;
/* Size: 37*(17+512)+3 = 19576 B */

/**
 * @brief The block written verbatim to PLATFORM_STORE_PROGRAMS.
 *
 * Layout mirrors PersistBlock_t: magic / version / payload / CRC-32.
 */
typedef struct {
    uint32_t       magic;
    uint32_t       version;
    ProgramStore_t store;
    uint32_t       checksum;  /**< CRC-32 of all preceding bytes */
} ProgramFlashBlock_t;
/* Size: 8 + 19280 + 4 = 19292 B — well within 128 KB sector */

_Static_assert(sizeof(ProgramStore_t) % 4 == 0,
               "ProgramStore_t must be a multiple of 4 bytes");

/*---------------------------------------------------------------------------
 * Output callback interface
 *
 * All I/O that the executor produces goes through a PrgmOutput_t instance,
 * so the executor sees neither the UI nor the graph: the firmware registers
 * ui_prgm.c's adapter (PrgmUi_Init), the tests and fuzzers their own.
 *---------------------------------------------------------------------------*/

/** The MODE screen's graph rows a program can set (guidebook p. 8-18). */
typedef enum {
    PRGM_GRAPH_PARAM,      /**< Param (on) / Function (off) */
    PRGM_GRAPH_CONNECTED,  /**< Connected (on) / Dot (off) */
    PRGM_GRAPH_SEQUENTIAL, /**< Sequence (on) / Simul (off) */
    PRGM_GRAPH_GRID,       /**< Grid On / Grid Off */
    PRGM_GRAPH_POLAR,      /**< Polar (on) / Rect (off) */
} PrgmGraphSetting_t;

/**
 * @brief  Output callbacks injected into the executor (Prgm_SetOutput).
 *         Members marked "may be NULL" are skipped when NULL; the others
 *         must be set.
 */
typedef struct {
    /** Disp, Disp <expr>, the Input prompt: commit one history pair
     *  (expr: the raw text, may be ""; result: formatted, may be "") and
     *  refresh the home screen. */
    void (*disp_text)(const char *expr, const char *result);
    /** Stop or the end of the program: show "Done". */
    void (*prog_done)(void);
    /** ClrHome, after CalcHistory_ClearScreen(): refresh the home screen. */
    void (*clr_home)(void);
    /** DispGraph: show the graph screen and draw it. Returns the error
     *  that stopped graphing (stopping the program), or CALC_OK. */
    CalcError_t (*disp_graph)(void);
    /** DispHome and the program's start: show the home screen. */
    void (*show_home)(void);
    /** Input <var>, after the "?" prompt: clear the entry line and show it. */
    void (*input_ready)(void);
    /** Input with no argument: the graph's free cursor; ENTER stores X and
     *  Y and resumes the program (guidebook p. 8-13). Returns the error that
     *  stopped graphing (stopping the program), or CALC_OK. May be NULL. */
    CalcError_t (*input_graph)(void);
    /** The program stopped with an error (or ON: ERROR 13) at @p line of
     *  program @p slot, byte @p offset of it when known (else 0): the error
     *  screen, whose Goto opens the editor there (guidebook p. 8-7). May be
     *  NULL. */
    void (*error)(CalcError_t err, uint8_t slot, uint16_t line, uint16_t offset);
    /** on: a program starts (clear the entry line, keys go to the program).
     *  off: it has ended, called before prog_done or error. May be NULL. */
    void (*running)(bool on);
    /** on: the program runs its lines; off: it has ended, stopped on an
     *  error, or waits for a key (Pause, Input), called after prog_done or
     *  error. The busy indicator (guidebook p. 1-6). May be NULL. */
    void (*busy)(bool on);
    /** A MODE graph command (Param, Dot, Grid On…). May be NULL. */
    void (*graph_mode)(PrgmGraphSetting_t setting, bool on);
    /** A line no program command matches: run it if it is a Home screen
     *  instruction the UI owns (DRAW, STAT, Y-VARS ON/OFF; guidebook p. 8-4)
     *  and return true, with @p err the error that stopped it or CALC_OK;
     *  false and the executor evaluates it. May be NULL. */
    bool (*instruction)(const char *line, CalcError_t *err);
} PrgmOutput_t;

/**
 * @brief  Register the active output callbacks.
 *
 * Must be called before Prgm_RunStart(). The firmware and the simulator
 * register ui_prgm.c's adapter (PrgmUi_Init); tests and fuzzers their own.
 */
void Prgm_SetOutput(const PrgmOutput_t *out);

/*---------------------------------------------------------------------------
 * Public API
 *---------------------------------------------------------------------------*/

/*---------------------------------------------------------------------------
 * Store accessors — use these instead of touching g_prgm_store directly.
 * g_prgm_store is no longer exported; prgm_exec.c owns it exclusively.
 *---------------------------------------------------------------------------*/

/** @brief Return the null-terminated name for @p slot (may be empty string).
 *  @p slot is a 0-based index (0–36), NOT the display ID character ('1','A',etc.).
 *  To convert a display ID to a slot index use Prgm_LookupSlot(). */
const char *Prgm_GetName(uint8_t slot);

/** @brief Return the null-terminated newline-delimited body for @p slot.
 *  @p slot is a 0-based index (0–36), NOT the display ID character.
 *  Display-ID to slot mapping: '1'–'9' → 0–8, '0' → 9, 'A'–'Z' → 10–35, 'θ' → 36. */
const char *Prgm_GetBody(uint8_t slot);

/** @brief Return true when @p slot has a non-empty name (i.e. is occupied).
 *  @p slot is a 0-based index (0–36). */
bool Prgm_IsSlotOccupied(uint8_t slot);

/**
 * @brief  Copy @p name into @p slot's name field, clamped to PRGM_NAME_LEN
 *         characters and null-terminated.
 */
void Prgm_SetName(uint8_t slot, const char *name);

/**
 * @brief  Append @p line (without a newline) to @p slot's body.
 *         A newline separator is inserted before @p line if the body is
 *         non-empty.  No-op if there is insufficient space in PRGM_BODY_LEN.
 */
void Prgm_AppendLine(uint8_t slot, const char *line);

/**
 * @brief  Replace @p slot's body with @p body, truncated to PRGM_BODY_LEN-1
 *         and always null-terminated.
 */
void Prgm_SetBody(uint8_t slot, const char *body);

/** @brief Zero both the name and body of @p slot. */
void Prgm_ClearSlot(uint8_t slot);

/**
 * @brief  Split a program body into lines at '\n': at most PRGM_MAX_LINES,
 *         each cut to PRGM_MAX_LINE_LEN - 1 characters. Used by the
 *         executor and the editor, each on its own buffer.
 * @return The line count, at least 1 (an empty body is one empty line).
 */
uint8_t Prgm_SplitLines(const char *body, char lines[PRGM_MAX_LINES][PRGM_MAX_LINE_LEN]);

/**
 * @brief  Zero g_prgm_store then load the saved programs, if valid.
 *         Safe to call before RTOS starts.  Silently keeps defaults on
 *         blank / corrupt sector.
 */
void Prgm_Init(void);

/**
 * @brief  Save the current g_prgm_store (PLATFORM_STORE_PROGRAMS).
 * @return true if it read back intact.
 */
bool Prgm_Save(void);

/**
 * @brief  Load g_prgm_store from PLATFORM_STORE_PROGRAMS.
 * @return true on success, false if blank or corrupt.
 */
bool Prgm_Load(void);

/*---------------------------------------------------------------------------
 * Execution API (defined in prgm_exec.c, called from calculator_core.c and
 * ui_prgm.c)
 *---------------------------------------------------------------------------*/

/**
 * @brief  Initialise executor state and start running program @p idx.
 *         Sets current_mode to MODE_PRGM_RUNNING and enters the run loop.
 */
void Prgm_RunStart(uint8_t idx);

/**
 * @brief  Main synchronous execution loop.
 *         Runs lines from prgm_run_pc until a pause point or end of program.
 *         Re-entered via PrgmUi_HandleRunningKey on ENTER after Pause/Input/Prompt.
 */
void Prgm_RunLoop(void);

/**
 * @brief  Reset all executor state variables to their initial (idle) values.
 *         Called on TOKEN_ON (save/power) and hard QUIT to prevent stale state.
 */
void Prgm_ResetExecutionState(void);

/**
 * @brief  Find a program slot by slot-ID string (e.g. "1","A") or user name.
 * @return 0-based slot index, or -1 if not found.
 */
int8_t Prgm_LookupSlot(const char *id);

/**
 * @brief  The program a call line names: "Prgm" + its number, letter or θ
 *         (guidebook p. 8-16), or the old form "prgm" + title or ID that
 *         programs saved before 2026-12-06 hold.
 * @return 0-based slot index, or -1 if @p line is not a call to a program.
 */
int8_t Prgm_CallTarget(const char *line);

/** @brief True if @p line starts with a program call ("Prgm" or the old "prgm"). */
bool Prgm_IsCall(const char *line);

/**
 * @brief  The ON key was pressed. A running program breaks before its next
 *         line with ERROR 13 (guidebook p. 8-7). Safe from an interrupt or
 *         another task while Prgm_RunLoop() runs on CalcCoreTask.
 * @return true if TOKEN_ON should still be sent: no program is running, or
 *         it is waiting at Pause or Input and needs the token to wake.
 */
bool Prgm_OnPressed(void);

/**
 * @brief  True from Prgm_RunStart() until the program ends, stops with an
 *         error or is reset (Prgm_ResetExecutionState), including while it
 *         waits at Pause or Input.
 */
bool Prgm_IsRunning(void);

/**
 * @brief  Break a program that is waiting (Pause, Input): ERROR 13 now.
 *         Call on CalcCoreTask.
 */
void Prgm_Break(void);

/**
 * @brief  Returns true when the executor is paused waiting for user input
 *         (Input / Pause command).  Used by PrgmUi_HandleRunningKey() in ui_prgm.c.
 */
bool Prgm_IsWaitingInput(void);

/**
 * @brief  The variable the pending Input stores to, by name ("A", "θ",
 *         "Xmin"), or "" for Pause and Input with no argument.
 */
const char *Prgm_GetInputVar(void);

/**
 * @brief  Clears the waiting-for-input flag and target variable after the user
 *         has provided input (pressed ENTER in MODE_PRGM_RUNNING).
 */
void Prgm_ClearInputWait(void);

/**
 * @brief  The program-slot identifier shown in menus and used by prgm<id>:
 *         slots 0-8 → "1"-"9", 9 → "0", 10-35 → "A"-"Z", 36 → "θ".
 *         @p out needs 3 bytes.
 */
void Prgm_SlotId(uint8_t slot, char *out);

/**
 * @brief  Check the command table's order: commands are matched by prefix,
 *         so an earlier, shorter one could hide a later one that starts with it.
 * @return The first hidden command's name, or NULL if none is hidden.
 */
const char *Prgm_CmdTableShadowed(void);

#endif /* PRGM_EXEC_H */
