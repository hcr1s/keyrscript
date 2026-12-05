# KeyRScript language reference (0.2.0)

Scripts are UTF-8 `.krs` text files. Each nonempty line is one statement. `#` begins a comment outside a quoted string. Arguments are separated by spaces. Use double quotes for arguments containing spaces; supported escapes are `\n`, `\t`, `\"`, and `\\`. Block headers end with `{` and the closing `}` must be on its own line. Commands are case insensitive.

| Statement | Meaning |
| --- | --- |
| `let name "value"` | Set a string variable. Use `${name}` in later arguments. |
| `print "text"` | Write to standard output. |
| `send "text"` | Type Unicode text into the foreground app with Windows `SendInput`. Elevated targets still reject input from a non-elevated script. |
| `key Ctrl+Shift+S` | Press and release a key chord. Modifiers: Ctrl, Alt, Shift, Win. |
| `keydown ShiftKey` | Hold a key until `keyup` or script exit. |
| `keyup ShiftKey` | Release a key. |
| `exit` | Stop the script and release keys held by `keydown`. |
| `sleep 500` | Wait milliseconds, from 0 to 3,600,000. |
| `move 100 200` | Move the cursor to screen coordinates. |
| `click` | Left click at the cursor. |
| `clipboard "text"` | Set clipboard text. |
| `run "notepad.exe"` | Open a program or document via Windows shell. |
| `repeat 3 { ... }` | Execute a block 0 to 10,000 times. |
| `if value == other { ... }` | Execute if strings match exactly. `!=` is also supported. Use `clipboard` as the left operand to read current clipboard text. |
| `hotkey Ctrl+Alt+G { ... }` | Register a global hotkey. Modifiers: Ctrl, Alt, Shift, Win. Key names use Windows Forms `Keys` names. Hotkeys must be at top level. |

Top-level statements run once. A script with hotkeys remains active after the top-level statements finish. Use `exit` in a hotkey block to stop it. A hotkey is ignored while another block is executing, to avoid overlapping actions. Actions wait for the triggering keys to be released; holding them for more than five seconds stops the script with an error. If registration fails because a key is in use, execution stops with an error. Held keys are released when the script exits. Errors include source line for parse and value errors. `--check` parses and validates literal key names without executing automation actions.

The language currently has strings, variables, equality conditions, and repeat blocks. It does not have arithmetic, user-defined functions, classes, module imports, hotstrings, GUI construction, window/control automation, image search, COM, or DLL calls. These omissions are intentional boundaries of version 0.2.0; script syntax is expected to evolve before 1.0.
