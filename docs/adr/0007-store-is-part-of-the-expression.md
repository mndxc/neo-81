# 0007. A store is part of the expression

**Status:** accepted, 2026-12-03

## Context

STO was a separate mode (`MODE_STO`) that waited for a letter and stored the
last answer. On the TI-81 (guidebook p. 1-20) STO inserts an arrow into the
expression, so `2+3->A` is typed, edited and recalled like any expression,
and the same text works in programs.

## Decision

STO inserts `->` and sets ALPHA for the variable name. ENTER runs the line
through `CalcStore_Execute()` (`calc_store.c`), which evaluates the left side
and stores it in a variable, θ, a matrix, a matrix element `[A](r,c)` or a
list element. Programs use the same function.

## Consequences

- One store path for the home screen and programs, tested once.
- `MODE_STO`, its handler and its special cases in history are gone.
- Y-VARS after a trailing `->` stores the expression's text in a Y= slot,
  as on the TI-81.
