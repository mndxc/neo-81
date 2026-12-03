# 0006. Tests run the real UI, headless, with Unity

**Status:** accepted, 2026-12-03

## Context

The UI was tested through stub headers that replaced LVGL and other
modules. The stubs drifted from the real code and hid drawing bugs. The plan
was to split each screen into a `*_logic.c` and a `*_view.c` so the logic
could be tested alone.

## Decision

Tests run the whole calculator on the real LVGL with a headless display
(`App/Tests/ui_test.h`): `UiTest_Press("2nd x^2 2 ENTER")` presses keys by
their labels, and tests check results, modes, state and screen pixels
(`UiTest_Pixel`). Unity is the test framework. The logic/view split was
dropped: running the views is better than avoiding them.

## Consequences

- About 600 lines of stubs and four stub headers were deleted.
- Drawing bugs fail tests (the dimmed trace readout was caught by a pixel test).
- Refactors are pinned by key-press tests written first, which found the
  alpha-lock and ZOOM FACTORS bugs.
- The UI suites link the whole app, so they build slower than unit tests.
