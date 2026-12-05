# Changelog

## [v0.3.0] - 2026-12-05

- `Arithmetic.cs`, `Script.cs`, `WindowsHost.cs`: added `calc` expressions, functions with parameters/local variables, `call`, `return`, `while`, `else`, ordered comparisons, `break`, and `continue`. Existing string syntax remains supported.
- `WindowsHost.cs`: loops yield to Windows and stop on Ctrl+C or an exit-only hotkey, including during sleep. Function call depth is limited to 64.
- `Program.cs`: runtime failures now return exit code 1. **Root cause:** `Main` returned zero after the host recorded an error.
- `Script.cs`: literal braces and comments parse correctly. **Root cause:** quoted token information was lost and unquoted comment scanning was incomplete.
- `WindowsInput.cs`: key chords preserve keys explicitly held by the script. **Root cause:** every chord released all its modifiers.
- `tests/`: added language and stop-message checks; repaired input harness state, Unicode encoding, timeout, and child cleanup. **Root cause:** delegate-local PowerShell assignments could falsely report a successful foreground test. Earlier 0.2.0 foreground test claims are not reliable evidence.

## [v0.2.0] - 2026-12-05

- Replaced SendKeys and mouse_event with checked Windows SendInput calls.
- Added Unicode text, key chords, held keys, parser key validation, and hotkey release handling.
- Compressed the self-contained Windows build to about 68 MiB and checked it without sidecar DLLs.

## [v0.1.0] - 2026-12-05

- First public parser and Windows runtime for simple automation scripts.
- Documented syntax, examples, and AutoHotkey capability map.
