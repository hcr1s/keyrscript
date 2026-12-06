# Roadmap

Senda 0.7.1 is a standalone, MIT-licensed Windows automation language. Its runtime, command-line interface, and language documentation remain free and open source. This roadmap is a list of priorities, not a promise of release dates or AutoHotkey compatibility.

1. **Validate desktop automation.** Expand foreground input testing across applications, keyboard layouts, and privilege levels. Add clipboard integration tests that preserve the user's data. Track executable size, startup time, and memory use on more than one machine.
2. **Finish the language foundation.** Bare variable references, explicit formatted strings, string-returning functions, reusable source inclusion, Boolean conditions, grouped arithmetic, and direct truth checks are implemented. Add explicit value types, collections, module namespaces, and structured error handling. Stabilize syntax and compatibility rules before 1.0.
3. **Broaden macro actions.** Five-button input, wheel axes, timed drag, relative screen movement, and cursor-position queries are implemented. Add input-state queries, window/client coordinate modes, context-sensitive hotkeys, and hotstrings. Verify real mouse input and cleanup on interactive desktops.
4. **Add automation APIs.** Basic window discovery, foreground queries, activation, and cancellable waits are implemented. Broader window management, control discovery/actions, clipboard reads into variables, timers, file/process operations, and pixel/image search are still missing. Each addition needs documented behavior, failure handling, and focused tests.
5. **Improve tools and distribution.** Add a formatter, editor support, machine-readable diagnostics, and a debugger protocol. Publish signed builds and convenient installation options once the runtime and release checks are dependable.

The [AutoHotkey comparison](autohotkey-research.md) records the wider gaps. Senda has a useful core for simple scripts; it is not yet a replacement for AutoHotkey's full automation environment.
