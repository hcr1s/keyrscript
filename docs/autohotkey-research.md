# AutoHotkey v2 research map

Reviewed against the [official AutoHotkey v2 documentation source](https://github.com/AutoHotkey/AutoHotkeyDocs/tree/v2/docs) and its [function index](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/index.htm). The official documentation currently spans hundreds of pages; this map groups its capabilities rather than claiming API-by-API parity.

| Area in AutoHotkey v2 | Representative documentation | KeyRScript 0.1.0 |
| --- | --- | --- |
| Language: expressions, variables, scope, control flow, errors | [Language](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/Language.htm), [Concepts](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/Concepts.htm) | Strings, variables, equality, repeat |
| Functions, closures, classes, objects, arrays, maps | [Functions](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/Functions.htm), [Objects](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/Objects.htm) | Not yet |
| Keyboard: hotkeys, hotstrings, remapping, Send, InputHook, key state | [Hotkeys](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/Hotkeys.htm), [Hotstrings](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/Hotstrings.htm), [InputHook](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/InputHook.htm) | Global hotkeys, Unicode text send, key chords and held keys |
| Mouse: movement, buttons, drag, scroll, cursor query | [MouseMove](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/MouseMove.htm), [MouseClickDrag](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/MouseClickDrag.htm) | Move and left click |
| Screen: pixel search, image search, coordinate modes | [ImageSearch](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/ImageSearch.htm), [PixelSearch](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/PixelSearch.htm) | Not yet |
| Windows: find, activate, move, title/text/position, window groups | [Win](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/Win.htm), [GroupAdd](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/GroupAdd.htm) | Not yet |
| App controls: read, focus, click, select, send | [Control](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/Control.htm) | Not yet |
| GUI, menus, tray, input dialogs and events | [Gui](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/Gui.htm), [Menu](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/Menu.htm) | Not yet |
| Files and directories: read/write, move/copy/delete, enumeration | [File](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/File.htm), [LoopFiles](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/LoopFiles.htm) | Not yet |
| INI and registry access | [IniRead](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/IniRead.htm), [RegRead](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/RegRead.htm) | Not yet |
| Processes and shell: launch, wait, close, query | [Run](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/Run.htm), [Process](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/Process.htm) | Shell open only |
| Clipboard and keyboard input capture | [ClipboardAll](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/ClipboardAll.htm), [ClipWait](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/ClipWait.htm) | Clipboard write and equality check |
| Timers, Windows messages, notifications, sound | [SetTimer](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/SetTimer.htm), [OnMessage](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/OnMessage.htm), [Sound](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/Sound.htm) | Not yet |
| Strings, regular expressions, math, dates, monitors | [String](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/String.htm), [Math](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/Math.htm), [Monitor](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/Monitor.htm) | Equality only |
| Windows interoperability: COM, DLL calls, callbacks, memory buffers | [DllCall](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/DllCall.htm), [ComObject](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/ComObject.htm) | Not yet |

AutoHotkey v2 is mature and its own [repository](https://github.com/AutoHotkey/AutoHotkey) is open source. KeyRScript should earn adoption through clear syntax, a small runtime, and eventual KeyR integration, not by implying it can replace all AutoHotkey scripts today.

## KeyR integration design

KeyR Extension API v1 currently permits scoped macro status/control, hotkeys, clipboard, UI surfaces, storage, and notifications. It deliberately rejects arbitrary scripts, shells, and filesystem operations. A paid editor extension therefore needs a new, explicit host capability to run a saved `.krs` script with user consent and a bounded lifetime. It should use KeyR's existing macro coordinator for record/play/pause/stop, and keep code execution outside ordinary extension surfaces. The editor can add templates, syntax diagnostics, recorder-to-script conversion, breakpoints, step control, and state inspection. Those tools can be sold while this runtime and reference stay free.
