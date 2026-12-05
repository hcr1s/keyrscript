# Senda

Senda is a small, free Windows automation language, distributed under the MIT license. It runs independently from the command line and uses its own syntax. The interpreter is written in C++20 and calls Windows APIs directly; users do not need .NET or another installed language runtime.

**Version 0.5.0 is a preview.** It supports basic macros, global hotkeys, variables, arithmetic, functions, and control flow. It does not run AutoHotkey scripts. See the [documented feature comparison](docs/autohotkey-research.md) for what AutoHotkey provides that Senda still lacks.

## Run a script

Download the Windows x64 archive from [the releases page](https://github.com/hcr1s/senda/releases), extract it, then run `senda.exe` on Windows 10 or later:

```powershell
.\senda.exe hello.senda
.\senda.exe --check hello.senda
```

Scripts are UTF-8 text files. `.senda` is the suggested extension; the interpreter does not require a particular extension. Hotkey scripts keep running until `exit` or Ctrl+C. Scripts run with the permissions of the account launching them, so read scripts before running them.

The 0.5.0 executable is **558,080 bytes (545 KiB)**, about **95% smaller** than the previous 11,301,654-byte managed build. It needs no installer or sidecar libraries. Its imported DLLs are supplied by Windows, including the [Universal CRT built into Windows 10 and later](https://learn.microsoft.com/en-us/cpp/porting/upgrade-your-code-to-the-universal-crt). Only the executable is needed to run scripts; the archive also includes examples, documentation, and license notices.

```text
call greet "Ada" 3

function greet name count {
  let index 0
  while ${index} < ${count} {
    calc index index + 1
    print "Hello ${name}, greeting ${index}"
  }
}
```

The [language reference](docs/language.md) describes every implemented statement, scope rule, limit, and exit code. The [examples](examples) include console-only scripts and a global hotkey script. Future language and tooling work is listed in the [roadmap](docs/roadmap.md).

## Build and contribute

Build on Windows with [Zig's C++ compiler](https://ziglang.org/download/). The build recipe uses C++20 with Zig 0.17.1. The compiler is a development dependency, not something end users install:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/build.ps1 -Zig C:\tools\zig\zig.exe
.\publish\senda.exe examples\hello.senda
```

Run the automated checks:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests/smoke.ps1 -Zig C:\tools\zig\zig.exe
powershell -NoProfile -ExecutionPolicy Bypass -File tests/language.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tests/control.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tests/standalone.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tests/native.ps1 -Zig C:\tools\zig\zig.exe
```

The build, smoke, and native-test scripts also accept the compiler path through `SENDA_ZIG`; otherwise they look for `zig` on PATH. The smoke check rebuilds and runs an isolated copy of the executable. Language tests cover output and diagnostics. Control tests send a stop message to the interpreter's own window during a busy loop and sleep. Native memory checks exercise text conversion and clipboard buffer limits without opening the clipboard.

Foreground input needs an available interactive desktop. Run `powershell -STA -NoProfile -ExecutionPolicy Bypass -File tests/input-harness.ps1` to exercise it; the harness requires focus and aborts if another app takes it. Automated language tests do not establish compatibility with every target application. Full clipboard integration and foreground input remain separate validation requirements.

Issues and contributions are welcome at [hcr1s/senda](https://github.com/hcr1s/senda). See the [changelog](docs/changelog.md) for release history and [third-party notices](THIRD_PARTY_NOTICES.md) for compiler/runtime component licenses.
