# TOML Lint for Notepad++

**English** | [한국어](README.ko.md)

An offline TOML syntax checker and formatter for Notepad++.
Errors are shown while you type, with hints on how to fix them, and a formatter aligns `=` without touching your comments, key order or values.

- No internet connection, runtime or external tools required — a single native DLL
- Parser: [toml++](https://github.com/marzer/tomlplusplus) v3.5.1 (TOML v1.1.0), bundled
- UI in English and Korean
- Requires Notepad++ 8.7 or later (x64, x86 or ARM64)

---

## Features

| | |
|---|---|
| **Real-time check** | Checks while typing (debounced), on save, on file open / tab switch, or manually |
| **Error display** | Squiggly underline at the error, an inline message box under the line, status bar summary |
| **Fix hints** | Explains 16 common mistakes, e.g. `True` → `true`, `null`, unquoted strings, `\` in Windows paths |
| **TOML 1.0 strict mode** | Reports TOML 1.1-only syntax so files stay readable by TOML 1.0 parsers |
| **Formatter** | Aligns `=` and trailing comments, normalizes spacing — verified to keep every value unchanged |
| **Settings in TOML** | `TomlLint.toml`, applied as soon as you save it |

## Installation

### Plugins Admin

`Plugins` › `Plugins Admin…` › `Available` › search for **TOML Lint** › `Install`
<!-- Available after the plugin is accepted into nppPluginList. -->

### Manual

1. Download `TomlLint-<version>-x64.zip` (or `-x86`, `-arm64`) from [Releases](https://github.com/dsy0007/TomlLint/releases).
2. Close Notepad++.
3. Extract `TomlLint.dll` to `<Notepad++ folder>\plugins\TomlLint\TomlLint.dll`.
   The folder name must be `TomlLint`, and the DLL must match your Notepad++ architecture (`?` › `About Notepad++`).
4. Start Notepad++. The menu appears under `Plugins` › `TOML Lint`.

## Usage

### Commands

| Command | Shortcut |
|---|---|
| Check TOML syntax | `Ctrl+Alt+Shift+T` |
| Format TOML (align `=`) | `Ctrl+Alt+Shift+A` |
| Clear error markers | |

Shortcuts can be changed in `Settings` › `Shortcut Mapper…` › `Plugin commands`.

All other menu items are on/off options: check timing, strict mode, hints, how errors are displayed, format on save, `=` / comment alignment and UI language (Auto / 한국어 / English).
**Auto** follows the Notepad++ UI language.

### Which files are checked

Files whose language is **TOML**, or whose name matches `file_patterns`
(default: `*.toml`, `Cargo.lock`, `Pipfile`, `poetry.lock`, `uv.lock`).
A manual check can be run on any file.

## Formatter

```toml
# before
[server]
host="127.0.0.1"
ports = [ 80,   443, 8080 ]  # ports
max_connections = 1000 # limit
```

```toml
# after
[server]
host            = "127.0.0.1"
ports           = [80, 443, 8080]  # ports
max_connections = 1000             # limit
```

**What it changes**

- Aligns `=` within each block (a block ends at a blank line or a table header)
- Aligns trailing comments within each block
- Normalizes spacing: `key = value`, `[1, 2]`, `{ a = 1 }`, `[a.b]`
- Removes trailing spaces, collapses repeated blank lines, keeps one blank line before each table
- Optional: indents sub-tables such as `[a.b]`

**What it never changes**

- Comments, key order, quote style, number notation
- The contents of multi-line strings, multi-line arrays and multi-line inline tables

**Selection** — if text is selected, only the selected lines are formatted and all of them are aligned to **one column**, across blank lines and table headers. Blank lines are left as they are.

**Safety**

1. Files with syntax errors are not formatted.
2. The result is parsed again and compared value by value with the original. If anything differs, nothing is applied.
3. The whole change is a single undo step (`Ctrl+Z`).

## TOML 1.0 strict mode

On by default. toml++ accepts TOML 1.1, so these TOML 1.1-only constructs are reported as errors:

| Construct | Example |
|---|---|
| Newline inside an inline table | `a = {`⏎`x = 1 }` |
| Trailing comma in an inline table | `a = { x = 1, }` |
| `\e` and `\xHH` escapes | `"\e[0m"`, `"\x41"` |
| Time without seconds | `07:32`, `1979-05-27T07:32Z` |

Turn it off if all your tools read TOML 1.1.

## Fix hints

| Mistake | Hint |
|---|---|
| `True`, `FALSE` | Booleans are lowercase: `true` / `false` |
| `null`, `None`, `nil` | TOML has no null — remove the key or use a default |
| `yes`, `no`, `on`, `off` | Not booleans — use `true` / `false` |
| `name = hello` | Strings must be quoted |
| `"abc` | Unclosed string |
| Same key or table twice | A key/table cannot be defined twice |
| `key: value` | Use `=` instead of `:` |
| `my key = 1` | Quote keys with spaces: `"my key" = 1` |
| `a = 1 b = 2` | One key/value pair per line |
| `a =` | A value is required |
| `01` | No leading zeros (octal: `0o17`) |
| `"C:\Users"` | `\` starts an escape — use `'C:\Users'` or `\\` |
| Missing `]` / `}` | Missing bracket or comma in array / inline table / table header |
| `2024-02-30` | Date/time out of range |

## Settings

Options are saved to **`TomlLint.toml`** in the Notepad++ plugin config folder
(installed: `%AppData%\Notepad++\plugins\config\`, portable: `<Notepad++ folder>\plugins\Config\`).
Open it with `Plugins` › `TOML Lint` › `Open settings file (TomlLint.toml)`. Changes apply as soon as you save.

```toml
[check]
realtime      = true  # check while typing
delay_ms      = 500   # real-time check delay (100-10000)
on_save       = true  # check when a file is saved
on_activate   = true  # check on file open / tab switch
strict_toml10 = true  # reject TOML 1.1-only syntax
# files to check: ".ext" = extension, otherwise full file name
file_patterns = [".toml", "Cargo.lock", "Pipfile", "poetry.lock", "uv.lock"]

[display]
language          = "auto"  # "auto" | "ko" | "en"
hints             = true    # show fix hints
annotation        = true    # inline error box below the line
underline         = true    # squiggly underline at the error
status_bar        = true    # result in the status bar
status_bar_detail = false   # include the full message

[format]
on_save               = false  # format before saving
align_entries         = true   # align '='
align_comments        = true   # align trailing comments
normalize_spacing     = true   # key = value, [1, 2], { a = 1 }
trim_trailing_spaces  = true
normalize_blank_lines = true   # one blank line max, one before tables
indent_tables         = false  # indent sub-tables like [a.b]
indent_width          = 2
align_max_key_width   = 40     # longer keys are not aligned
comment_max_column    = 80     # longer lines are not comment-aligned
```

- If the file has a syntax error, the previous settings are kept and the error is reported.
- The file is rewritten when an option is changed from the menu; hand-written comments are not kept.
- Settings from `TomlLint.ini` (v1.2 and earlier) are migrated automatically; the old file is renamed to `TomlLint.ini.bak`.

## Building from source

Requirements: Visual Studio 2022 or later with **Desktop development with C++**. No other dependencies — everything needed is in `vendor/`.

```bat
build.bat x64          :: build\x64\Release\TomlLint.dll
build.bat Win32        :: 32-bit
build.bat ARM64        :: ARM64
build.bat x64 test     :: build and run unit tests
install.bat x64        :: copy to Notepad++ (asks for administrator rights)
```

`build.bat` locates Visual Studio with `vswhere`, so it works from a normal command prompt. A `CMakeLists.txt` is also provided.

### Release

```bat
package.bat x64 Win32 ARM64   :: dist\TomlLint-<ver>-<arch>.zip, SHA256SUMS.txt, nppPluginList entries
```

The version is defined once in `src/version.h`. Pushing a tag `v<version>` builds all architectures on GitHub Actions and publishes a Release with the zips, hashes and nppPluginList entries.

### Layout

```
src/TomlLint.cpp     plugin entry points, checking, display, menu, UI strings
src/StrictCheck.h    TOML 1.1-only syntax scanner (strict mode)
src/Hints.h          fix-hint detection
src/Formatter.h      text-based formatter
src/Equivalent.h     value-tree comparison used to verify formatting
src/SettingsToml.h   TomlLint.toml read/write
src/version.h        plugin version (single source)
tests/               unit tests and sample files
.github/workflows/   CI build, tests and release
vendor/              Notepad++ plugin headers, toml++
```

## Limitations

- Only the first error in a file is reported (the parser stops at the first error).
- Parser error messages are in English; hints, menus and dialogs follow the UI language.
- Strict mode detects the four TOML 1.1 changes listed above.
- Error markers use Scintilla annotations; another plugin that also uses annotations on the same document may clear them.
- The status bar result is shown in the "document type" field, which Notepad++ resets on tab switch.

## Changelog

See [CHANGELOG.md](CHANGELOG.md).

## License

TOML Lint is licensed under the GNU General Public License v2.0 or later — see [LICENSE](LICENSE).

Third-party components:

- [toml++](https://github.com/marzer/tomlplusplus) by Mark Gillard — MIT License
- [Notepad++ plugin template](https://github.com/npp-plugins/plugintemplate) headers — GPL-2.0
