# Roadmap

This repository is at 0.4.0. The language is free and open source. The proposed paid KeyR extension is an editor and workflow product, not a fee to execute scripts.

## Language milestones

1. Make input dependable: Unicode `SendInput` and key up/down are in place; add click variants, wheel and drag, foreground targeting, hotkey cancellation, and broader hardware checks.
2. Grow the language: arithmetic, functions with parameters/local scope, `else`, loops and cancellation are implemented. Next: typed values, Boolean expressions, function return values, files/modules and structured errors.
3. Add automation APIs: hotstrings, window/control discovery and actions, clipboard reads, image/pixel search, timers, process and file operations. Define explicit trust and consent for scripts that can run programs or modify files.
4. The trimmed self-contained runtime is about 10.8 MiB (84% smaller than 0.3.0). Next: evaluate Native AOT when a C++ toolchain is available, publish signed builds, and measure startup/memory across machines.
5. Add tooling: formatter, machine-readable diagnostics, source maps and a debugger protocol. Stabilize the language and version compatibility before 1.0.

## KeyR extension milestones

1. Extend KeyR's permission model with an explicit script execution grant. Keep ordinary extension surfaces unable to execute arbitrary code. Package the free runtime with the paid extension or use a reviewed host library; do not require a separate user installation.
2. Build an editor surface with syntax highlighting, completion, templates, validation, search, backup, import/export, and accessibility support.
3. Convert KeyR recorded macro events to editable script actions and let scripts call KeyR's existing macro coordinator for record/play/pause/stop. Preserve timing, speed, repeats, and unsaved-macro safeguards.
4. Add debugging: breakpoints, step/pause, variable view, action trace, target-window inspection, and clear errors. Test with real keyboard/mouse hardware and elevated/non-elevated targets.
5. License the editor and integration tools through KeyR's existing paid-package mechanism. Keep the language runtime, CLI, syntax reference, and basic debugging protocol free.

The extension implementation belongs in the KeyR repository after the runtime interface and security model are settled. KeyR currently grants macro control and UI/storage capabilities, but has no script-execution capability.
