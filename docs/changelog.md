# Changelog

## 0.7.7 - 2026-12-06

- Add `settimer` for repeating, one-shot, reset, and cancel operations on zero-parameter functions, using positive/negative/zero intervals.
- Keep timer-only scripts alive; dispatch callbacks cooperatively while idle, coalesce overdue intervals, and preserve callback changes to their own schedules.
- Reuse ordinary function invocation and scope handling. Document timing/interruption limits and test callback errors, cancellation, rescheduling, included functions, and active timer limits.

## 0.7.6 - 2026-12-06

- Add `try`, `catch name`, `finally`, and `throw` for runtime error recovery, preserving original file/line diagnostics across functions and included files.
- Run cleanup on ordinary completion, errors, returns, and loop transfers. Prevent return/break/continue from escaping cleanup; keep exit/cancellation immediate.
- Validate handler ordering and all function calls in handlers/cleanup before execution. Add nested-error, scope, control-transfer, cancellation, and simulated automation recovery tests.

## 0.7.5 - 2026-12-06

- Accept script arguments through the CLI and GUI launcher; add `argcount` and `arg`, preserving Unicode, empty values, spaces, quotes, and option-looking text.
- Add entry-script path/directory and working-directory queries, plus process-local directory changes.
- Add named environment reads, existence checks, updates, and deletion with Unicode/size validation and process-local scope. Add isolated runtime and launcher tests and document failure behavior.

## 0.7.4 - 2026-12-06

- Add built-in math functions directly inside arithmetic and conditions: absolute value, rounding, roots/powers, min/max, trigonometry, exponentials, and logarithms.
- Support nested calls, comma-separated arithmetic arguments, bounded call depth, and syntax validation without evaluating short-circuited branches.
- Share function validation/evaluation between arithmetic and conditions; document numeric domains and rounding limits with regression tests and a runnable example.

## 0.7.3 - 2026-12-06

- Add `strlen`, `substr`, `strfind`, `strreplace`, `trim`, `strlower`, and `strupper`, with bare-variable inputs and scoped destinations.
- Count substring/search positions in Unicode code points, including supplementary-plane characters. Bound text inputs/results to 32 MiB and validate arguments before assignment.
- Document exact search/replacement, invariant Windows case mapping, indexing, and remaining string-library gaps. Add a runnable text example and Unicode, boundary, scope, invalid-input, and size-limit tests.

## [v0.7.2] - 2026-12-06

- Added `keystate`/`mousestate` current-down-state queries and cancellable `keywait`/`mousewait` with explicit states and timeouts.
- Added `clipread` into local/global variables and cancellable `clipwait` for Unicode clipboard format availability, without modifying clipboard contents.
- Added literal/dynamic argument validation, documentation of Windows state/clipboard limitations, examples, and simulated Windows-boundary tests for transitions, timeouts, cancellation, Unicode reads, and clipboard contention.

## [v0.7.1] - 2026-12-06

- Added right/middle/extra-button clicks while preserving `click()` as left click; added `mousedown`/`mouseup`, `scroll`/`scrollx`, `moverel`, `mousepos`, and timed `drag`.
- Added AHK-style button aliases, variable/formatted arguments, validation before actions, and script-held button cleanup on exit/error/cancellation. Click and drag reject taking over a button already held by the script.
- Added mouse examples and updated the existing AHK feature comparison and language reference with coordinate, timing, scrolling, and cleanup limits.
- Added parser/bounds checks, native Windows input-format checks, simulated-runtime lifecycle tests, and an isolated foreground-input harness. Real input validation depends on an available foreground desktop.

## [v0.7.0] - 2026-12-06

- Bare names now read variables in runtime arguments, assignments, function arguments/returns, loops, and conditions. Quoted text stays literal. Undefined names report source diagnostics instead of falling back to text.
- Added explicit `f"Hello {name}"` strings with `{{`/`}}` brace escaping, syntax validation, and no recursive evaluation. Existing `${name}` substitution remains as a legacy compatibility exception; new scripts do not need it.
- Conditions accept adjacent variable arithmetic such as `count-1`; quoted `"clipboard"` is now ordinary text. The special clipboard comparison requires bare `clipboard` on the left.
- Key commands now accept variable/formatted arguments and validate them before sending input. Top-level hotkeys and include paths remain static literals.
- **Migration:** quote old bare text (`print ready` becomes `print("ready")`, `let name Ada` becomes `let name "Ada"`) and single key names. Variable/parameter/result names must be unquoted and cannot use reserved words. See the migration section in the language reference.
- Updated all shipped examples and added variable, formatting, scope, short-circuit, validation, and compatibility checks.

## [v0.6.9] - 2026-12-06

- Added `winfind` and `winactive` queries with local/global string results, plus `winactivate`, `winwait`, `winwaitactive`, and `winwaitclose` with explicit cancellable timeouts.
- Added title-substring, executable-filename, window-class, and decimal-handle selectors for visible top-level windows. Activation restores minimized windows and confirms foreground state before continuing.
- Documented matching, timeout, focus, and Windows activation limits; added a Notepad hotkey example and updated the existing AHK feature comparison.
- Added real-window integration checks and regression coverage for selectors, query scope, timeouts, syntax-only checks, and cancellation during waits.

## [v0.6.8] - 2026-12-06

- Replaced the condition parser with one grammar for all `if` and `while` expressions. Fixed whitespace-dependent behavior, quoted operator values, adjacent closing parentheses, and incorrect arithmetic dispatch in v0.6.6/v0.6.7.
- Added arithmetic parentheses, direct truth checks, and numeric-zero handling; bounded expression nesting to 64 levels.
- Preserved string equality, variable substitution, and clipboard comparison behavior, with short-circuit evaluation of Boolean operators.
- Rejected empty/trailing command arguments and unexpected text after a parenthesized call.
- Added regression coverage for condition evaluation, syntax-only checks, skipped clipboard reads, source diagnostics, and malformed calls.

## [v0.6.7] - 2026-12-06

- Allowed arithmetic expressions on either side of `if` and `while` comparisons.
- Updated syntax and AutoHotkey comparison documentation for Boolean expressions and condition arithmetic.

## [v0.6.6] - 2026-12-06

- Added `and`, `or`, `not`, and parentheses to `if` and `while` comparison conditions, with short-circuit evaluation.
- Kept the original three-argument condition syntax working.

## [v0.6.5] - 2026-12-06

- Reverted the broad syntax changes from v0.6.4 after feedback. Function definitions, calls, assignments, and blocks use the original Senda forms again.
- Added compact `^`, `!`, `+`, and `#` chord aliases to `hotkey` and `key`, with optional paired backticks inside quoted chords.
- Added optional parentheses for automation and output commands, including `hotkey("^!q") { ... }`.

## [v0.6.4] - 2026-12-06

- Released broader Luau-inspired and AHK-style syntax forms. Superseded by v0.6.5 after feedback; those broader forms are no longer supported.

## [v0.6.3] - 2026-12-06

- Show the script name in the tray tooltip and context menu.
- Add **Show terminal**, a closable read-only window for recent `print` output, and **Edit script** to the tray menu. Double-clicking the tray icon also opens the terminal.

## [v0.6.2] - 2026-12-06

- Added `senda-run.exe`, a GUI subsystem launcher for double-clicked scripts. It creates no console window and adds a notification-area icon with an Exit menu while running.
- Updated the per-user file association to use the GUI launcher; `senda.exe` remains available for terminal use and `--check`.

## [v0.6.1] - 2026-12-06

- Added a per-user Windows `.senda` file association installer and uninstaller so scripts can be run by double-clicking. The installer copies the runtime to a stable location and adds an Edit action for Notepad. The release includes one-click setup commands.
- Added `--launch` for file association launches, displaying script failures in a Windows dialog.
- Updated the getting-started guide around a hotkey macro and included the installer scripts in release archives.

## [v0.6.0] - 2026-12-06

- Added string function results through `return value` and `call function arguments ... -> destination`. Results are assigned in the caller's scope; bare returns and fallthrough produce an empty string.
- Added top-level source inclusion with paths relative to the including file, canonical file deduplication, cycle detection, and shared function/global scope. Cross-file forward calls are supported.
- Added source-file and line diagnostics and validation of the complete source set before top-level execution. Source loading accepts regular files only and rejects missing files, invalid UTF-8, duplicate functions, more than 32 active or 256 unique files, files over 16 MiB, and total source over 64 MiB.
- Added source-loading and return-value test coverage and a runnable two-file example. Updated the language reference and AutoHotkey comparison to describe the implemented features and remaining gaps.
- Passed 50 language cases, 19 source-loading cases, smoke/native boundary checks, interruption during loops/sleep/nested captured calls, and executable dependency inspection. The Windows x64 binary is 586,752 bytes (573 KiB).

## [v0.5.0] - 2026-12-05

- Named the language Senda and made the project documentation entirely standalone.
- Replaced the managed interpreter with a C++20 runtime using Windows system APIs. The executable no longer bundles or requires .NET.
- Reduced the Windows x64 executable from 11,301,654 to 558,080 bytes (545 KiB), approximately 95%. Native import checks permit only Windows system libraries, including the built-in Universal CRT on Windows 10 and later.
- Preserved the existing language syntax and limits; examples now use `.senda`. Script file extensions are not enforced.
- Added a native compiler build script and ported native memory checks. Updated the existing language, smoke, and cancellation tests for the new executable.
- Passed smoke, 35 language cases, stop-message checks, native memory/boundary checks, and executable dependency inspection. Foreground input and clipboard integration remain unverified.
- Replaced the outdated capability map with a sourced comparison against AutoHotkey v2, distinguishing partial support from absent features.

## [v0.4.0] - 2026-12-05

- Moved the earlier managed runtime to .NET 10 LTS and removed its Windows Forms dependency.
- Added a hidden native Windows message loop, runtime trimming, a local virtual-key table, and native Unicode clipboard/cursor calls. The self-contained executable decreased from 68.3 MiB to about 10.8 MiB.
- Added bounded clipboard contention retries, ownership-safe memory transfer, and a 32 MiB text limit. Invalid text is rejected before clearing the clipboard.
- Language, cancellation, and native text-memory checks passed. Full clipboard integration and foreground input were not verified; Windows denied an isolated clipboard test. Tests did not change user clipboard data.

## [v0.3.0] - 2026-12-05

- Added `calc`, functions with parameters/local variables, `call`, `return`, `while`, `else`, ordered comparisons, `break`, and `continue`.
- Made loops and sleeps responsive to Ctrl+C and exit-only hotkeys; limited function call depth to 64.
- Fixed runtime errors returning exit code zero, quoted braces losing their literal meaning, trailing comment parsing, and key chords releasing explicitly held modifiers.
- Added language and stop-message checks. Repaired input-harness state, Unicode encoding, timeout, and child cleanup. Earlier 0.2.0 foreground test claims are not reliable evidence because delegate-local PowerShell state could falsely report success.

## [v0.2.0] - 2026-12-05

- Added checked Windows `SendInput` calls, Unicode text, key chords, held keys, parser key validation, and hotkey release handling.
- Compressed the managed self-contained Windows build to about 68 MiB and checked execution without sidecar DLLs.

## [v0.1.0] - 2026-12-05

- Published the first parser and Windows runtime for simple automation scripts, with syntax documentation, examples, and an AutoHotkey capability map.
