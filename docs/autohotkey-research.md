# AutoHotkey v2 research map

Reviewed against the [official AutoHotkey v2 documentation source](https://github.com/AutoHotkey/AutoHotkeyDocs/tree/v2/docs) and its [function index](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/index.htm). The official documentation currently spans hundreds of pages; this map groups its capabilities rather than claiming API-by-API parity.

| Area in AutoHotkey v2 | Representative documentation | KeyRScript 0.1.0 |
| --- | --- | --- |
| Language: expressions, functions, closures, classes, objects, arrays, maps, exceptions | [Functions](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/Functions.htm), [Objects](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/Objects.htm) | Strings, variables, equality, repeat only |
| Keyboard: hotkeys, hotstrings, remapping, Send, InputHook | [Hotkeys](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/Hotkeys.htm), [Hotstrings](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/Hotstrings.htm), [Send](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/Send.htm) | Global hotkeys and literal send |
| Mouse and screen: movement, clicks, pixel and image search | [Click](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/Click.htm), [ImageSearch](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/ImageSearch.htm) | Move and left click |
| Windows and controls: find, activate, move, read, click, send | [Win](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/Win.htm), [Control](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/Control.htm) | Not yet |
| GUI and menus: windows, controls, events, dialogs | [Gui](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/Gui.htm) | Not yet |
| Files, directories, registry, processes, shell | [File](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/File.htm), [Run](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/Run.htm) | Shell open only |
| Clipboard, timers, messages, sound, networking through libraries | [Function index](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/index.htm) | Clipboard write only |
| Windows interoperability: COM, DllCall, callbacks, memory buffers | [DllCall](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/DllCall.htm), [ComObject](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/ComObject.htm) | Not yet |

AutoHotkey v2 is mature and its own [repository](https://github.com/AutoHotkey/AutoHotkey) is open source. KeyRScript should earn adoption through clear syntax, a small runtime, and eventual KeyR integration, not by implying it can replace all AutoHotkey scripts today.

## KeyR integration design

KeyR Extension API v1 currently permits scoped macro status/control, hotkeys, clipboard, UI surfaces, storage, and notifications. It deliberately rejects arbitrary scripts, shells, and filesystem operations. A paid editor extension therefore needs a new, explicit host capability to run a saved `.krs` script with user consent and a bounded lifetime. It should use KeyR's existing macro coordinator for record/play/pause/stop, and keep code execution outside ordinary extension surfaces. The editor can add templates, syntax diagnostics, recorder-to-script conversion, breakpoints, step control, and state inspection. Those tools can be sold while this runtime and reference stay free.
