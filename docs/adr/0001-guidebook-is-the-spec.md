# 0001. The TI-81 Guidebook is the specification

**Status:** accepted, 2026-11

## Context

"Behaves like a TI-81" has to mean something checkable. Memory of the real
calculator is unreliable, and the hardware is 30 years old.

## Decision

The TI-81 Guidebook (TI's copyright, so not in this repo; TI publishes it free,
see [What's not in this repo](../../README.md#whats-not-in-this-repo)) is
the behavioural spec. A feature is planned from its chapter, and tests cite
its page (`p. 3-10`). Every place the firmware knowingly differs goes in
[DEVIATIONS.md](../DEVIATIONS.md), with the reason.

## Consequences

- An unrecorded difference is a defect, not a design choice. Several bugs
  were found this way (store arrow, program errors, alpha-lock keys).
- `test_guidebook.c` replays the guidebook's worked examples key by key.
- The guidebook itself cannot be committed (copyright); contributors need
  their own copy to check behaviour.
