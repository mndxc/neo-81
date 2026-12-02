# Security policy

Neo-81 is firmware for a standalone calculator: no network, no accounts, no servers. The bugs that matter here are ones that crash the calculator or damage what it has saved:

- **Memory safety:** out-of-bounds writes or stack corruption in the expression parser, tokenizer or program executor.
- **Input handling:** an expression or program that crashes or hangs the calculator.
- **Flash:** anything that could corrupt saved data or erase firmware.

**To report one privately**, open a [GitHub private vulnerability report](https://github.com/mndxc/STM32F429-TI81-Calculator/security/advisories/new) with the input (keys, expression or program listing) that triggers it, and what you saw. You'll get a reply within 7 days. Only the latest `main` is maintained.
