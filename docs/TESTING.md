# Testing

Neo-81 is tested in two places: host test suites, which run on any PC and in
CI on every push, and a manual checklist on the hardware for what a PC can't
see (LCD, keypad matrix, FLASH, power).

## Host tests

The suites need only CMake and a C compiler. They use
[Unity](https://github.com/ThrowTheSwitch/Unity) (vendored in
`third_party/unity`). From the repo root:

```bash
cmake -S App/Tests -B build-tests
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

Each suite is one executable, `build-tests/test_<name>`, which can run alone
and prints one line per test. `ctest` gives every suite a 30 s timeout: an
infinite loop is a failure, not a hung CI job.

| Suite | What it covers |
|---|---|
| `guidebook` | The TI-81 Guidebook's worked examples, pressed key by key through the real keypad map and key handlers. The result line must match the book character for character. |
| `calc_engine` | Tokenizer, order of evaluation, RPN evaluator, number formatting (10 digits, Sci, Eng, Fix), range and error rules, matrices, property checks (sin² + cos² = 1 over random angles) |
| `parse_eval` | The parse-once / evaluate-many API used by graphing, against `Calc_Evaluate` |
| `error_codes` | `ERROR nn` strings and the cursor offset of syntax errors |
| `param`, `yvars` | Parametric equations (T) and Y₁–Y₄ references |
| `stat` | 1-Var statistics and the four regressions |
| `expr_util`, `expr_buffer` | The expression buffer: UTF-8 cursor movement, insert and overwrite, overflow |
| `normal_mode`, `mode_topology` | Home-screen key handling; every mode has exactly one route |
| `menu_state`, `ui_menu_screen` | Menu navigation |
| `prgm_exec`, `prgm_cmd_table` | The program interpreter |
| `persist_roundtrip` | Saved data: round trip, CRC-32, every single-bit corruption detected |
| `graph_render` | Function plotting into an in-memory framebuffer, pixel by pixel |

### Guidebook examples

`App/Tests/test_guidebook.c` holds a table of the guidebook's examples:

```c
{ "2-2", "2nd x^-1 (-) 1 . 2 ENTER", "1.2", false },
```

page, keys as the book prints them, the result it shows. Adding an example is
one line. Examples that open a menu are marked `needs_menu` and reported as
ignored until the menu logic runs on the host (ROADMAP refactor step 5).

### Adding a test

1. Add `static void test_something(void)` to the suite it belongs to, using
   Unity's assertions: `TEST_ASSERT_EQUAL_INT`, `TEST_ASSERT_EQUAL_STRING`,
   `TEST_ASSERT_DOUBLE_WITHIN`, and their `_MESSAGE` forms.
2. Add `RUN_TEST(test_something);` to that file's `main()`.
3. A new suite is `App/Tests/test_<name>.c` plus one line in
   `App/Tests/CMakeLists.txt`: `neo81_test(<name> SOURCES ...)`.

Prefer a table of cases over repeated code, and say in the message which
case failed.

### Sanitizers and coverage

```bash
cmake -S App/Tests -B build-asan -DSANITIZE=ON     # AddressSanitizer + UBSan, stops at the first report
cmake -S App/Tests -B build-cov  -DCOVERAGE=ON     # then: gcovr --root . --filter App/Src/ --branch build-cov
scripts/static_analysis.sh                         # cppcheck, fails on any finding
```

---

## Hardware Validation

Since the UI and hardware peripheral interactions (FLASH, LCD, Keypad) cannot be easily mocked on the host, they are validated manually.

### Hardware Test Checklist
All hardware validation (normal mode, MODE menu, VARS/Y-VARS, MATRIX, graphing, DRAW, STAT, PRGM) is in [docs/hardware_checklist.md](hardware_checklist.md).

### CI quality gate

Every push and pull request runs ([build.yml](../.github/workflows/build.yml)):

- all host suites (firmware and bring-up) under GCC, Clang, and Clang with ASan + UBSan;
- branch coverage of every `App/Src` file the tests compile;
- cppcheck over `App/Src` and `bringup/src`;
- both firmware images (STM32F429 calculator, STM32H743 bring-up), with `-Werror` on all `App/` sources.
