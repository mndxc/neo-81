# 0004. The maths engine keeps no state

**Status:** accepted, 2026-12-03

## Context

The engine read variables, ANS, matrices and MODE settings from globals
spread across the UI. Tests had to reset hidden state, and five overlapping
evaluate functions each fetched a different subset.

## Decision

Everything the engine reads comes in a `CalcContext_t`: variables, matrices,
ANS, angle mode, the Y= equations and statistics. The engine (`calc_parse.c`,
`calc_eval.c`, `calc_matrix.c`, `calc_format.c`) has no `static` state. The
firmware's one instance is `calc_state.c`. The API is four functions:
`Calc_Evaluate`, `Calc_EvaluateAt`, `Calc_Parse`, `Calc_Eval`.

## Consequences

- Engine tests build a context, evaluate, and check; no order dependence.
- The fuzzer can drive the engine with arbitrary contexts.
- The engine is in the `neo81_core` library, which is compiled without LVGL:
  a UI dependency in it fails the build.
