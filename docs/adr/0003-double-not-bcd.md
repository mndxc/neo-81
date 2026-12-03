# 0003. Numbers are binary `double`, not BCD

**Status:** accepted, 2026-12-03

## Context

The TI-81 computes in 13-digit BCD floating point. The firmware used `float`
(7 digits), too few for the 10 digits the TI-81 shows. Options: a BCD
library, or `double` with TI-81 rounding rules at the edges.

## Decision

`double` everywhere in the engine, with the TI-81's rules applied where they
are visible: results shown to 10 digits, comparisons rounded to 13 digits on
both sides (so `.1+.2=.3` is true), ERROR 01 at |x| ≥ 1E100, underflow to 0
below 1E-99. Recorded in [DEVIATIONS.md](../DEVIATIONS.md) ("Number format").

## Consequences

- Simple code, and fast on the H743's double-precision FPU.
- Long chains of operations can differ from a TI-81 in the last stored
  digits, because values are not rounded to 13 digits after every step.
- Saved data changed format (persist v10); old saves are discarded, not
  misread, thanks to the version and CRC-32 check.
