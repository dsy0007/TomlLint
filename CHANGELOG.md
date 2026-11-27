# Changelog

## 1.3.0 — 2026-11-27

- Settings moved from `TomlLint.ini` to **`TomlLint.toml`** (`[check]`, `[display]`, `[format]` tables). Existing `.ini` settings are migrated automatically and the old file is renamed to `TomlLint.ini.bak`.
- A syntax error in the settings file is reported and the previous settings are kept.
- License: GPL-2.0-or-later. Version defined once in `src/version.h`; release packaging (`package.bat`) and GitHub Actions release workflow.
- Formatter: new `comment_max_column` option — lines longer than this are not used for trailing-comment alignment, so one long line no longer pushes every comment to the right.

## 1.2.1 — 2026-11-27

- Format shortcut changed to `Ctrl+Alt+Shift+A` (`Ctrl+Alt+Shift+F` is the Notepad++ default for *Unfold current level*).
- Formatting a selection aligns all selected lines to one column, across blank lines and table headers, and leaves blank lines unchanged.

## 1.2.0 — 2026-11-27

- Formatter: `=` alignment, trailing-comment alignment, spacing normalization, trailing-space removal, blank-line cleanup, optional sub-table indentation.
- Formatting is verified: the result must parse to exactly the same values as the original, otherwise it is not applied. Single undo step.
- Format on save (off by default).

## 1.1.0 — 2026-11-26

- TOML 1.0 strict mode (on by default).
- Fix hints for 16 common mistakes.
- Shorter status bar message, with an option for the full message.
- Korean / English UI (Auto follows the Notepad++ language).

## 1.0.0 — 2026-11-26

- First version: real-time, on-save, on-open and manual TOML syntax checking with underline, inline message and status bar display.
