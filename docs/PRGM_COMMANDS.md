# PRGM Command Reference

All commands supported by the PRGM execution engine (`prgm_exec.c`).
Commands are entered via the **CTL** and **I/O** sub-menus in the program editor,
or typed directly using the keypad.

---

## Errors and breaking a program

An error in any line (an expression, a store, `If`, `IS>(`, `DS<(`, `Disp`) stops
the program on the ERROR screen, as on the home screen (guidebook p. 1-26).
`1:Goto Error` opens the program in the editor at that line; `2:Quit` goes to the
home screen. Pressing ON while a program runs, or while it waits at `Pause` or
`Input`, stops it the same way with ERROR 13 BREAK (guidebook p. 8-7). A wrong
entry at `Input` stops it with that entry's error. Blank lines do nothing.

## Control Flow (CTL menu)

### `If <expr>`

Evaluates `<expr>`. If the result is non-zero (true), the next line executes normally.
If the result is zero (false), the immediately following line is skipped (**single-line If only**).

```
If A>5
Disp "BIG"       ← skipped when A≤5
```

Block `If` (with `Then`/`Else`/`End`) is not supported.

### `Goto <lbl>`

Unconditional jump to the line immediately after `Lbl <lbl>`. If no matching label is
found, the program stops with ERROR 14 PRGM.

```
Goto A
```

Label identifier is a **single character** (A–Z, 0–9).

### `Lbl <lbl>`

Defines a jump target. Has no effect during normal sequential execution — it is a no-op
that `Goto` uses as a destination.

```
Lbl A
Disp "HELLO"
Goto A
```

Label identifier is a **single character** (A–Z, 0–9).

### `IS>(<var>,<val>)`

**Increment and Skip if greater.** Adds 1 to `var`, then skips the next line if
`var > val`.

```
IS>(I,5)
Disp "NOT DONE"   ← skipped once I exceeds 5
```

Equivalent to: `I+1→I : If I>val : (skip next line)`.

### `DS<(<var>,<val>)`

**Decrement and Skip if less.** Subtracts 1 from `var`, then skips the next line if
`var < val`.

```
DS<(I,1)
Disp "NOT DONE"   ← skipped once I drops below 1
```

### `Pause`

Halts execution and waits for the user to press **ENTER**. No variable is stored.
Useful for displaying a value before continuing.

```
Disp "RESULT="
Disp Ans
Pause
ClrHome
```

### `End`

Recognized as a keyword (no syntax error), but is a **no-op** in the current
implementation. Block structures (`If/Then/Else/End`, `While`, `For(`) are not
supported; `End` is retained for source compatibility only.

### `Stop`

Terminates the program immediately. The executor returns to normal calculator mode
and displays `Done`. Any remaining lines are not executed.

### `Prgm<ID>`

Calls another program as a subroutine. `<ID>` is its number, letter or θ
(1–9, 0, A–Z, θ), never its title, so renaming a program doesn't break its
callers (p. 8-16). `Prgm` and the ID are one symbol: DEL removes both.
Execution transfers to the first line of that program; when it ends,
execution resumes at the line after the call.

Calls nest up to 10 deep; an 11th is ERROR 15 PRGM. An empty slot is an empty
program: the call returns at once.

```
PrgmA          ← calls program A
Prgm1          ← calls program 1
```

`Prgm<ID>` is inserted by selecting a program in the **EXEC** tab of the
PRGM menu. In the main calculator, entering `Prgm1` and pressing **ENTER**
runs the program and shows `Done`.

**Removed in 2026-12-06 firmware: `prgm<title>`.** Programs saved before then
call by title or ID in lower case (`prgmAREA`, `prgm1`); those lines still run,
the title looked up as before. Likewise the lower-case `rowSwap(`, `row+(`,
`*row(`, `*row+(` and `round(` still evaluate (now `RowSwap(` … `Round(`), and
since 2026-12-07 `iPart`, `fPart`, `int`, `rand` (now `IPart`, `FPart`, `Int`,
`Rand`) and `nDeriv(expr,X,value[,ΔX])`, which the guidebook's
`NDeriv(expr,ΔX)`, at the current X, replaced.

---

## Input / Output (I/O menu)

### `Disp <arg>`

Displays a value in the history area.

- **String literal** — `Disp "text"` — displays the string between the quotes.
- **Expression** — `Disp <expr>` — evaluates the expression and displays the formatted
  result. The result is also stored in Ans.

```
Disp "HELLO"
Disp 2+2          ← displays 4, Ans=4
Disp A*B
```

Multiple `Disp` calls accumulate in the history; `ClrHome` clears them.

### `Input <var>`

Displays `?` and waits for the user to type a value and press **ENTER**. The entered
expression is evaluated and the result stored in `<var>`.

```
Input A
Disp A*2
```

`<var>` must be a single letter A–Z.

### `DispHome`

Switches the display to the calculator home screen (hiding any graph or menu overlay)
without clearing history content. Useful after `DispGraph` to return to the text
output view.

### `DispGraph`

Renders the current graph equations and switches the display to the full-screen graph
canvas. Execution continues on the next line immediately (non-blocking).

```
1→Xmin
10→Xmax
DispGraph
Pause
DispHome
```

### `ClrHome`

Clears all history rows from the display and resets the recall offset. The screen
appears blank until the next output or user input.

---

## MODE Settings (MODE sub-menu)

These commands mirror the interactive MODE screen settings. They are entered via the
**PRGM MODE** sub-menu (NUMBER and GRAPH tabs) in the program editor.

### `Norm`

Sets Normal (auto) display notation. Equivalent to selecting **Norm** on the MODE screen.

### `Sci`

Sets Scientific display notation. All results are shown as `a.bbbE±n`.

### `Eng`

Sets Engineering display notation. Exponent is always a multiple of 3.

### `Fix <0–9>`

Sets Fixed decimal display with the given number of decimal places (0–9).
The digit argument is required.

```
Fix 2       ← display 2 decimal places
Fix 0       ← display integers only
```

### `Float`

Sets Floating (auto) decimal display. Cancels any active `Fix` setting.

### `Rad`

Sets Radian angle mode. Affects all trig evaluations for the remainder of the program.

### `Deg`

Sets Degree angle mode. Affects all trig evaluations for the remainder of the program.

### `Function`

Switches to Function (Y=) graphing mode. Equivalent to selecting **Func** on the MODE screen.

### `Param`

Switches to Parametric graphing mode. Equivalent to selecting **Param** on the MODE screen.

### `Connected`

Sets Connected graph style: curve pixels are joined by line segments.

### `Dot`

Sets Dot graph style: only individual pixels are plotted; no line segments are drawn.

### `Sequence`

Sets Sequential plotting: each Y= equation is drawn completely before the next begins.

### `Simul`

Sets Simultaneous plotting: all enabled equations advance one column at a time together.

### `Grid Off`

Disables graph grid dots. Two-word command; must be entered exactly as `Grid Off`.

### `Grid On`

Enables graph grid dots. Two-word command; must be entered exactly as `Grid On`.

### `Rect`

Sets Rectangular (X/Y) coordinate display at the graph cursor and in TRACE readout.

### `Polar`

Sets Polar (R/θ) coordinate display at the graph cursor and in TRACE readout.

---

## DRAW, STAT and Y-VARS ON/OFF Instructions

These run in a program as on the Home screen (guidebook p. 8-4), and the program
goes on to its next line. The code is the Home screen's (`Calc_TryInstruction`),
reached through the executor's `instruction` output callback. In the editor, the
menus copy them to the cursor.

- **DRAW** (`2nd DRAW`, p. 5-2): `ClrDraw`, `Line(`, `PT-On(`, `PT-Off(`, `PT-Chg(`,
  `DrawF`, `Shade(` draw on the graph and show it.
- **STAT** (`2nd STAT`, p. 7-2): `1-Var`, `LinReg`, `LnReg`, `ExpReg`, `PwrReg` calculate
  and show the results (data they can't use stops the program: ERROR 18 INVALID for fewer
  than two points or a 1-Var frequency that isn't a whole number ≥ 0, ERROR 02 MATH for a
  vertical or horizontal line, ERROR 04 MATH for ln of a value ≤ 0); `Hist`, `Scatter`, `xyLine` plot the data (Hist with more than
  36 bars stops the program with ERROR 16); `ClrStat`, `xSort`, `ySort` change the data.
- **Y-VARS ON/OFF** (`2nd Y-VARS`, p. 3-19): `All-On`, `Y₁-On` … `X₃t-On`, `All-Off`,
  `Y₁-Off` … `X₃t-Off` select or unselect functions in the Y= list.

```
ClrDraw
Line(-5,-5,5,5)
Shade(X+1,X^3-8X)
Pause            ← look at the graph
```

---

## Assignment

### `<expr>→<var>`

Evaluates `<expr>` and stores the result, then updates Ans. The destination is
a variable (A–Z, θ), a matrix (`[A]`), a matrix element (`[A](r,c)`) or a
statistics data point (`{x}(n)`, `{y}(n)`): the same `calc_store.c` code as on the
home screen. The `→` arrow is entered via the **STO→** key.

```
5→A
A*2→B
sin 45→X
I*J→[A](I,J)
```

---

## General Expression Lines

Any line that does not match a keyword is treated as an expression. It is evaluated using
the same engine as the main calculator. The result is stored in Ans but is **not** displayed
unless followed by `Disp Ans`. An error stops the program (below).

```
A+B*C           ← result stored in Ans, not shown
Disp Ans        ← show it
```

---

## Limits

| Resource | Limit |
|---|---|
| Program slots | 37 (1–9, 0, A–Z) |
| Program name length | 8 characters |
| Program body size | 512 bytes |
| Lines per program | 64 |
| Characters per line | 47 (+ null) |
| Subroutine call depth | 10 (the 11th nested `prgm` is ERROR 15, p. B-5) |

The TI-81 shares 2400 bytes between all programs and the statistics data (p. 8-3); here each program has its own 512 bytes and the statistics data always holds 150 points ([DEVIATIONS](DEVIATIONS.md)). A full program takes no more characters, menu items or new lines (`body_fits`, `prgm_editor.c`).

---

## Storage

Programs are saved in their own region of the W25Q128 flash (`PLATFORM_STORE_PROGRAMS`),
independently of calculator variables. They persist across power cycles and are loaded on boot. Saving occurs when
the user presses **2nd+ON** (same as variable persistence).
