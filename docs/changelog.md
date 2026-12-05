# Changelog

## [v0.4.0] - 2026-12-05

- `keyrscript.csproj`, `tests/native/`: moved to .NET 10 LTS because .NET 8 reached end of support; users still receive a self-contained executable.
- `keyrscript.csproj`, `WindowsLoop.cs`, `WindowsHost.cs`: removed the Windows Forms dependency, added a hidden native Windows message loop with async continuation dispatch, and enabled runtime trimming. Self-contained executable reduced from 68.3 MiB to about 10.8 MiB.
- `Keys.cs`, `WindowsInput.cs`: preserved existing key names using a local virtual-key enum without the desktop framework.
- `WindowsDesktop.cs`: added native Unicode clipboard and cursor calls, bounded clipboard contention retries, ownership-safe memory transfer, and a 32 MiB text limit. Invalid text is rejected before clearing the clipboard.
- `tests/`: async sleep resumption, existing language/cancellation regressions, and native text-memory checks pass. Full clipboard integration and foreground input are still unverified; isolated clipboard testing was denied by Windows. No user clipboard data was changed by tests.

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
