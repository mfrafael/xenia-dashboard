# Instructions for AI agents

- `src/` is Xiboca's interface (imported at its commit 617d9f7); `host/desktop/`
  is the desktop window. Draw only through `src/gfx`.
- A function goes into all four dashboards at once, with its button in each legend.
- C++20, no warnings, no exceptions, no RTTI (as Xiboca, so changes travel).
- Every source file starts with its name, purpose, copyright and
  `SPDX-License-Identifier: GPL-3.0-or-later`; keep ORION's lines.
- Text is English, shown through `i18n::tr`.
- Tests first; `make test` must pass. Games and people in tests are invented.
- Nothing personal in versioned files. Never write to the 1.x configuration.
- Commits are small, one line. Nothing is pushed without the owner asking.
