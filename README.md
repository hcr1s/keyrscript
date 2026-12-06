# Senda

Senda is a small, free Windows automation language, distributed under the MIT license. It runs independently from the command line and uses its own syntax. The interpreter is written in C++20 and calls Windows APIs directly; users do not need .NET or another installed language runtime.

**Version 0.7.7 is a preview.** It supports basic macros, global hotkeys, cooperative timers, variables, arithmetic with built-in math functions, Boolean conditions, functions with string return values, control flow with try/catch/finally, Unicode-aware text processing, reusable source files, and basic window targeting with cancellable waits. Conditions support grouped arithmetic, comparisons, and direct truth checks; see [conditions.senda](examples/conditions.senda). Senda accepts short modifier symbols inside hotkey strings while keeping its own statement and block syntax. It does not run AutoHotkey scripts. See the [documented feature comparison](docs/autohotkey-research.md) for what AutoHotkey provides that Senda still lacks.

## Write and run a macro

Download the Windows x64 archive from [the releases page](https://github.com/hcr1s/senda/releases), extract it, and double-click **Install Senda.cmd** once. It installs the file association for your Windows account.

Create `my-macro.senda` in a text editor, then double-click it to run without a console window. The tray icon shows the script's name. Double-click the icon to view the terminal, or right-click it for **Show terminal**, **Edit script**, and **Exit Senda**. The terminal is a read-only window with the most recent `print` output (up to 65,536 characters); closing it keeps the script running. The script below stays active until Ctrl+Alt+Q is pressed. Ctrl+Alt+G types a greeting into the focused application:

```text
hotkey("^!g") {
  send("Hello from Senda!")
  key("Enter")
}

hotkey("^!q") {
  exit()
}
```

`^` means Ctrl and `!` means Alt. The existing `hotkey Ctrl+Alt+G { ... }` form still works. A quoted chord with paired backticks, such as ``hotkey("`^!q`")``, also works. Parentheses are optional for ordinary commands; function definitions and control-flow blocks keep their Senda syntax. See the [language reference](docs/language.md).

Right-click a `.senda` file and choose **Edit** to open it in Notepad. To remove the association and installed executable, double-click **Uninstall Senda.cmd**. If Windows has another app chosen for `.senda`, use **Open with → Choose another app** and select Senda once.

You can still run or check scripts from PowerShell:

```powershell
.\senda.exe examples/hello.senda
.\senda.exe --check examples/hello.senda
.\senda.exe examples/arguments.senda "Ada Lovelace"
```

Scripts are UTF-8 text files. `.senda` is the suggested extension; the interpreter does not require a particular extension. Scripts with hotkeys or active timers keep running until those are removed, `exit`, or Ctrl+C. Scripts run with the permissions of the account launching them, so read scripts before running them.

Each 0.7.7 executable is about **665 KiB** and needs no sidecar libraries. The command-line executable is roughly **95% smaller** than the previous managed build. Its imported DLLs are supplied by Windows, including the [Universal CRT built into Windows 10 and later](https://learn.microsoft.com/en-us/cpp/porting/upgrade-your-code-to-the-universal-crt).

Bare names read variables; quoted text is literal. Use `f"Hello {name}"` only when inserting values into longer text. See [variables.senda](examples/variables.senda).

```text
call greet "Ada" -> message
print message

function greet name {
  return f"Hello {name}"
}
```

See [math.senda](examples/math.senda) for nested math calls in arithmetic and conditions. See [text.senda](examples/text.senda) for length, substring, search, replacement, trimming, and case conversion using ordinary variables.

The [language reference](docs/language.md) describes every implemented statement, scope rule, limit, and exit code. The [examples](examples) include console-only scripts and a global hotkey script. Run [include-demo.senda](examples/include-demo.senda) to see a function loaded from another file and its return value captured. Include paths resolve relative to the file containing the `include`, so the example also works when launched from a different directory. Future language and tooling work is listed in the [roadmap](docs/roadmap.md).

Upgrading from 0.6.x: quote literal words such as `print("ready")` and `let name "Ada"`. Existing `${name}` substitutions remain supported, but bare names now mean variables. See [migration notes](docs/language.md#migrating-scripts-from-06x).

## Project layout

This Git repository contains `src/` for the interpreter, `tests/` for automated checks, `examples/` for scripts shipped to users, `docs/` for the reference, and `tools/` for build and install scripts. In a local checkout, the build creates a sibling `tests/build/` folder outside the repository. Use `tests/scratch/` beside the repository for personal scripts. The sibling `tests/archive/` holds earlier build files on this machine. Only `repository/` is pushed to GitHub.

## Build and contribute

Build on Windows with [Zig's C++ compiler](https://ziglang.org/download/). The build recipe uses C++20 with Zig 0.17.1. The compiler is a development dependency, not something end users install:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/build.ps1 -Zig C:\tools\zig\zig.exe
.\..\tests\build\senda.exe examples\hello.senda
```

Run the automated checks:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests/smoke.ps1 -Zig C:\tools\zig\zig.exe
powershell -NoProfile -ExecutionPolicy Bypass -File tests/language.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tests/source.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tests/runtime.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tests/control.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tests/launcher.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tests/windows.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tests/standalone.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tests/native.ps1 -Zig C:\tools\zig\zig.exe
powershell -NoProfile -ExecutionPolicy Bypass -File tests/mouse.ps1 -Zig C:\tools\zig\zig.exe
powershell -NoProfile -ExecutionPolicy Bypass -File tests/state.ps1 -Zig C:\tools\zig\zig.exe
```

The build, smoke, and native-test scripts also accept the compiler path through `SENDA_ZIG`; otherwise they look for `zig` on PATH. The smoke check rebuilds and runs an isolated copy of the executable. Language tests cover output and diagnostics; [source tests](tests/source.ps1) cover function results, included files, and source-loading failures. Runtime context tests cover script arguments, entry/working paths, and isolated process environment changes. Control tests send a stop message to the interpreter's own window during a busy loop and sleep. Native memory checks exercise text conversion and clipboard buffer limits without opening the clipboard.

Window integration checks create a disposable offscreen window and may briefly activate it; they do not send keyboard/mouse input or open the clipboard. They cover selectors, visibility, waits, timeouts, and activation outcomes. See [window-hotkey.senda](examples/window-hotkey.senda) for a Notepad-targeted macro.

Mouse controls include all five buttons, wheel axes, relative movement, cursor queries, and timed dragging. See [mouse-position.senda](examples/mouse-position.senda) for a read-only query and [mouse-drag.senda](examples/mouse-drag.senda) for a hotkey example. `tests/mouse.ps1` builds the real interpreter with simulated Windows input/cursor calls to verify lifecycle and cancellation without moving the real cursor. Those substitutions are confined to the test build. `tests/state.ps1` similarly checks input-state transitions and clipboard read/wait behavior with simulated APIs; it does not read or write the real clipboard.

Foreground input needs an available interactive desktop. Run `powershell -STA -NoProfile -ExecutionPolicy Bypass -File tests/mouse-harness.ps1` for the isolated mouse-input test; it takes focus and sends input only after its test window is foreground. Run `powershell -STA -NoProfile -ExecutionPolicy Bypass -File tests/input-harness.ps1` to exercise it; the harness requires focus and aborts if another app takes it. Automated language tests do not establish compatibility with every target application. Full clipboard integration and foreground input remain separate validation requirements.

Issues and contributions are welcome at [hcr1s/senda](https://github.com/hcr1s/senda). See the [changelog](docs/changelog.md) for release history and [third-party notices](THIRD_PARTY_NOTICES.md) for compiler/runtime component licenses.
