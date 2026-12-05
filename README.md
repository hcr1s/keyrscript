# KeyRScript

KeyRScript is a small, free Windows automation language inspired by AutoHotkey. It is an independent open-source project and is **not** AutoHotkey compatible. The interpreter is a .NET 8 Windows application with no third-party packages. A separate KeyR extension is planned to add visual authoring, recorder conversion, and debugging tools; the language remains free.

## Start

Install the [.NET 8 SDK](https://dotnet.microsoft.com/download/dotnet/8.0) on Windows 10 or 11, then:

```powershell
dotnet run --project keyrscript.csproj -- examples/hello.krs
dotnet run --project keyrscript.csproj -- --check examples/hotkey.krs
```

To make a standalone executable:

```powershell
dotnet publish keyrscript.csproj -c Release -r win-x64 --self-contained true -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true -p:EnableCompressionInSingleFile=true -o publish
```

Run `publish/keyrscript.exe script.krs`, or download the [0.3.0 preview executable](https://github.com/hcr1s/keyrscript/releases/tag/v0.3.0). Global hotkey scripts stay running until `exit` or Ctrl+C. Scripts have the same access to your desktop as the user account running them; read scripts before running them.

The compressed self-contained Windows executable is currently about **68 MiB** because it bundles the .NET desktop runtime. A framework-dependent build is smaller but requires the .NET 8 Desktop Runtime. Reducing the downloadable size remains an open requirement before a general release.

## Language

Version 0.3.0 adds arithmetic, functions with parameters and local variables, while loops, and if/else:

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

See [the language reference](docs/language.md) and [the AutoHotkey research map](docs/autohotkey-research.md). This is an early release with a deliberately small, documented feature set.
See the [roadmap](docs/roadmap.md) for language and KeyR integration work.

## Project

MIT licensed. Issues and contributions are welcome. Run these checks from the checkout on Windows:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests/smoke.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tests/language.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tests/control.ps1
```

The smoke check publishes a self-contained executable. Language tests cover output and diagnostics; the control test sends a stop message to the script's own window during a busy loop and sleep. On an available interactive desktop, run `powershell -STA -NoProfile -ExecutionPolicy Bypass -File tests/input-harness.ps1` for foreground input. It requires focus and aborts if another app takes it. The 0.3.0 harness fixes a false-pass defect in earlier versions; earlier claims of hardware validation should not be relied on.
