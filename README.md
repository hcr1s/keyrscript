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
dotnet publish keyrscript.csproj -c Release -r win-x64 --self-contained true -p:PublishSingleFile=true -o publish
```

Run `publish/keyrscript.exe script.krs`. Global hotkey scripts stay running until the process is stopped. Scripts have the same access to your desktop as the user account running them; read scripts before running them.

The self-contained Windows executable is currently about **153 MB** because it bundles the .NET desktop runtime. A framework-dependent build is smaller but requires the .NET 8 Desktop Runtime. Reducing the downloadable size is an open requirement before a general release.

## Language

See [the language reference](docs/language.md) and [the AutoHotkey research map](docs/autohotkey-research.md). This is an early release with a deliberately small, documented feature set.
See the [roadmap](docs/roadmap.md) for language and KeyR integration work.

## Project

MIT licensed. Issues and contributions are welcome. Run the [smoke check](tests/smoke.ps1) after changes.
