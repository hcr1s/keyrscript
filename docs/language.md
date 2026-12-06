# Senda language reference (0.6.9)

Senda runs UTF-8 `.senda` files on Windows. After installing the per-user file association, double-click a script to run it without a console window. Its tray icon displays the script name; double-click the icon to show the terminal, or right-click for **Show terminal**, **Edit script**, and **Exit Senda**. The terminal is a read-only view of recent `print` output (up to 65,536 characters) and can be closed without stopping the script. Script failures appear in a Windows dialog. Run `senda script.senda` from a terminal to execute it with console diagnostics, or `senda --check script.senda` to validate it without performing automation actions. This reference describes the implemented language; syntax can still change before 1.0.

## Statements, strings, and comments

Each nonempty line contains one statement. Separate arguments with whitespace. Commands, variable names, and function names are case insensitive. Names start with an ASCII letter or underscore and contain only ASCII letters, digits, or underscores.

Automation and output commands can also use parentheses, such as `send("Hello")`, `key("Enter")`, `sleep(500)`, `move(100, 200)`, `print("ready")`, `click()`, and `exit()`. `hotkey("^!q") {` keeps the same `{ ... }` block as `hotkey Ctrl+Alt+Q {`. Parentheses change only the spelling of a command; they do not add expressions or variable lookup. For example, `print(name)` prints the literal word `name`, while `print("${name}")` prints the variable. Function definitions, function calls, assignments, conditions, and loops retain the forms documented below.

Double quotes group an argument containing spaces or an empty string. Supported escapes inside strings are `\n`, `\t`, `\"`, and `\\`. A closing quote must be followed by whitespace, a comment, or the end of the line. `#` starts a comment anywhere outside a quoted string, including directly after an argument. Quoted `"{"`, `"}"`, and `"#"` are ordinary text.

Block headers end with a separate `{` token. Put the closing `}` on its own line. Block bodies cannot appear on the header line. `else {` belongs on a new line after the preceding `}`; blank lines and comments may appear between them.

```text
print "{ # ordinary text }" # comment
let path "C:\\work\\notes.txt"
```

## Variables and arithmetic

All stored values are strings. `let` creates or replaces a variable; it does not evaluate arithmetic. `${name}` substitutes a variable's value into an argument, quoted or unquoted. An undefined variable is an error. Substitution does not recursively expand text contained in a variable.

```text
let name "Ada"
let count 4
print "Hello ${name}"
calc total (count + 1) * 2
print "Total: ${total}"
```

`calc name expression` evaluates arithmetic and stores its result as an invariant numeric string. Use bare variable names inside expressions: `calc count count + 1`, not `${count}`. Expressions support `+`, `-`, `*`, `/`, `%`, unary `+` and `-`, and parentheses. Multiplication, division, and remainder bind more tightly than addition and subtraction; operators at the same precedence evaluate from left to right. Numeric literals accept a decimal point and scientific notation, such as `.5`, `2.25`, and `1e3`.

Arithmetic uses finite IEEE 754 double values, so decimal results may include rounding error. Variables used in arithmetic must contain numbers. Division or remainder by zero, nonnumeric operands, and nonfinite results are runtime errors. `--check` validates expression syntax without reading variables or calculating: `calc value 1 / 0` passes syntax checking and fails when executed.

Assignments outside functions, including inside hotkey and loop blocks, update globals. Each function call has its own local variables. Within a function, `let` and `calc` always write locally, even when a global has the same name. Reads first use that function's locals, then globals. A function cannot read its caller's locals or change globals directly. Blocks within a function share that call's local scope. A captured function result is assigned in the caller's scope: local when the caller is a function, global otherwise.

## Conditions and loops

`if` and `while` accept comparisons, arithmetic, Boolean combinations, and individual values. All forms use the same expression rules and the existing `{ ... }` blocks. `${name}` reads a variable. Quoted strings support the same escapes and substitutions as other commands; substituted text stays data and cannot introduce operators or comments.

```text
let count 3
let name Ada
if (${count}+1)*2 >= 8 and not (${name} == "" or ${name} == "guest") {
  print("Matched")
}
```

Operator precedence, highest first: unary `+`/`-`; `*`/`/`/`%`; binary `+`/`-`; comparisons; `not`; `and`; `or`. Parentheses group either arithmetic or Boolean expressions. Operators are case insensitive. `and` and `or` short-circuit: the unused branch is parsed and validated but does not read variables or the clipboard, or perform calculations. Thus `if false and ${missing} > 0 { ... }` does not read the missing variable.

| Operator | Meaning |
| --- | --- |
| `==`, `!=` | Exact, case-sensitive string equality. `2` and `2.0` remain different. Arithmetic results use the same numeric formatting as `calc`. |
| `<`, `<=`, `>`, `>=` | Numeric ordering; both values must contain finite numbers. |
| `+`, `-`, `*`, `/`, `%` | Finite double arithmetic, as in `calc`. Division or remainder by zero and nonfinite results are errors. |
| `not`, `and`, `or` | Boolean operations, yielding `true` or `false`. |

A value used by itself is false when it is empty, the word `false` (case insensitive), or a finite numeric zero such as `0`, `-0`, or `0.0`. Other nonempty values, including `true`, are true. This applies to quoted values and variable contents too. Storage still uses strings; these rules do not introduce typed Boolean variables.

Use `${count}` in conditions for an unambiguous variable reference. In arithmetic, a bare name with a separated operator also reads a variable: `count + 1`. Contiguous bare text such as `file-name` remains a literal for compatibility; quote literal words that coincide with `and`, `or`, or `not`. Strings containing arithmetic punctuation should also be quoted when there is any ambiguity.

If the left comparison value expands to `clipboard` (case insensitive), that comparison reads the current clipboard text. This includes a quoted `"clipboard"`. Each evaluated comparison reads it once, and skipped comparisons do not read it.

```text
if ${count} >= 3 {
  print "Three or more"
}
else {
  print "Fewer than three"
}

while ${count} > 0 and not false {
  calc count count - 1
}
```

`repeat count {` runs a block a fixed number of times; the integer count is evaluated once on entry and must be from 0 to 10,000. `while` reevaluates its entire condition before each iteration. `break` leaves the nearest loop; `continue` starts its next iteration. Both must be in a loop in the same function or top-level scope. Loops yield periodically so cancellation stays responsive.

`--check` validates the whole expression, including skipped branches, without evaluating it. Chained comparisons such as `1 < x < 3` are rejected; write `${x} > 1 and ${x} < 3`. Parentheses, unary signs, and `not` share a limit of 64 nested levels. Function calls and collections in conditions are still unsupported.

## Functions

Define a function at the top level using `function name parameter ... {` and invoke it with `call name argument ...`. Definitions can appear before or after their calls. Function names must be unique, parameter names must be unique within a function, and each call must supply exactly the declared number of arguments.

Arguments are strings, with substitutions evaluated in the caller's scope before the callee receives them. Calls can appear inside functions, loops, conditions, and hotkeys. Functions may call themselves.

`return` ends the current function immediately, including from inside its nested loops. It accepts zero or one string argument. `return "Hello ${name}"` returns a substituted string; bare `return` and reaching the closing brace return the empty string. Return arguments do not evaluate arithmetic: calculate a value first, then use `return ${result}`. `return` is valid only inside a function.

Use `call function arguments ... -> destination` to capture a returned string. The destination must be a variable name, not a substitution. It is created or replaced in the caller's scope after the callee returns. A call without `-> destination` discards the result. The destination is not passed as a function argument.

Only an unquoted, standalone `->` token in a call marks the result destination. Quote `"->"` to pass those characters as an ordinary argument. For example, `call echo "->" -> symbol` passes one argument and captures the result in `symbol`.

```text
call double 21 -> answer
print "Answer: ${answer}"

function double value {
  calc result value * 2
  return ${result}
}
```

This example makes no changes to the desktop and prints `Item 1: 2`, `Item 3: 6`, and `Finished` on separate lines:

```text
let limit 4
call report ${limit}
print "Finished"

function report limit {
  let index 0
  while ${index} < ${limit} {
    calc index index + 1
    if ${index} == 2 {
      continue
    }
    if ${index} == 4 {
      break
    }
    calc doubled index * 2
    print "Item ${index}: ${doubled}"
  }
  return
}
```

## Including source files

`include "relative/path.senda"` loads another script file into the same program. It is allowed only at the top level and takes one literal, nonempty path. Paths cannot contain NUL or `${...}` substitutions. A relative path is resolved from the directory of the file containing the `include`, not the process's current working directory. Forward slashes avoid escaping Windows backslashes inside quoted paths.

Each physical file is included only once, using its canonical identity; repeating an include does not repeat its top-level statements. An include that reaches a file still being loaded is a cycle and is rejected. Included files share the program's global variables and function definitions; inclusion does not create a module namespace or private scope. Top-level statements are inserted where the include appears. Functions can be called before their definition, including a definition in a later included file.

`main.senda`:

```text
call greeting "Ada" -> message
print "${message}"
include "greetings.senda"
```

`greetings.senda`:

```text
function greeting name {
  return "Hello ${name}"
}
```

The entire source set is loaded and validated before any top-level statement executes. Sources must be regular files. Missing files, invalid UTF-8, include cycles, and duplicate function names therefore fail before the program prints output or performs automation. Diagnostics have the form `C:\path\file.senda: Line N: message`; a missing include is reported at its include statement. `--check` loads and validates the same source set without running it. Loading is limited to 32 simultaneously active files, 256 unique files, 16 MiB per file, and 64 MiB total source bytes.

See [include-demo.senda](../examples/include-demo.senda) and [greetings.senda](../examples/greetings.senda) for a runnable two-file example.

## Automation and output commands

| Statement | Meaning |
| --- | --- |
| `print "text"` | Write one line to standard output. |
| `send "text"` | Send Unicode text to the foreground application using Windows `SendInput`. A non-elevated script cannot inject input into an elevated target. |
| `key Ctrl+Shift+S` | Press and release a key chord, preserving keys already held by this script. Modifier prefixes are Ctrl (or Control), Alt, Shift, and Win. |
| `keydown ShiftKey` | Hold a key until `keyup` or normal script shutdown. Repeating `keydown` for the same held key has no effect. |
| `keyup ShiftKey` | Send a key release and remove that key from the script's held-key set. |
| `sleep 500` | Wait an integer number of milliseconds from 0 to 3,600,000. The wait can be cancelled. |
| `move 100 200` | Move the cursor to screen coordinates. Each coordinate must be an integer from -32,768 to 32,767. |
| `click` | Left click at the cursor. |
| `clipboard "text"` | Set Unicode clipboard text; `clipboard ""` clears it. Embedded NUL is rejected. UTF-16 data including its terminator is limited to 32 MiB for reads and writes. |
| `run "notepad.exe"` | Ask the Windows shell to open a program or document. This command accepts one path or target, not a separate command-line argument list. |
| `exit` | Stop the whole script, including from a function, and release its held keys. |

Key names use Windows virtual-key names compatible with the earlier runtime, such as `Enter`, `Tab`, `F6`, `A`, `D1`, `ControlKey`, and `ShiftKey`. Chords accept named modifiers or compact symbols: `^` is Ctrl, `!` is Alt, `+` is Shift, and `#` is Win. Thus `^!q` means `Ctrl+Alt+Q`. A quoted chord may also have paired backticks, as in ``hotkey("`^!q`")``; the backticks are stripped from the chord. Modifier prefixes differ from standalone key names: use `key("^a")` for a chord and `keydown ControlKey` to hold Control. Mouse button names are not accepted as keyboard keys. `key`, `keydown`, `keyup`, and `hotkey` require literal key names; `${name}` substitution is not supported for these arguments. The parser validates them before execution.

## Window targeting and waits

Window commands accept a selector string, with variable substitution. Prefixes and matches are case insensitive using Windows ordinal comparison:

| Selector | Match |
| --- | --- |
| `title:Notes` | A window title containing `Notes`. |
| `exe:notepad.exe` | The owning process's executable filename, without a path. Processes whose identity cannot be queried are skipped. |
| `class:Notepad` | An exact window class name. |
| `id:123456` | An unsigned decimal window handle previously returned by `winfind`. `id:0` matches nothing. |

Only visible top-level windows match; child controls and hidden windows do not. Minimized windows still match. When multiple windows match, `winfind` and `winactivate` select the first Windows enumerates; that order is not guaranteed. Use the returned handle to refer to the same window in subsequent operations. Handles can become invalid and Windows can eventually reuse them after a window closes. Selector text must be nonempty, contain no NUL, and fit in 32,767 UTF-16 code units. Title matching examines up to that many code units of the caption.

| Statement | Meaning |
| --- | --- |
| `winfind editor "exe:notepad.exe"` | Store a matching window's decimal handle in `editor`, or `0` if none matches. |
| `winactive focused "id:${editor}"` | Store `true` if the foreground window matches, otherwise `false`. |
| `winwait "exe:notepad.exe" 5000` | Wait until a matching visible window exists. |
| `winwaitactive "id:${editor}" 2000` | Wait until the foreground window matches. |
| `winwaitclose "id:${editor}" 5000` | Wait until no visible window matches. Hiding a window also satisfies this wait. |
| `winactivate "id:${editor}" 2000` | Select an existing matching window, request restoration if minimized, request activation, and confirm that this window is foreground and restored. |

All six commands also accept parentheses and commas, for example `winfind(editor, "exe:notepad.exe")`. Query destinations are literal variable names and follow the same local/global assignment rules as `let`; existing values are replaced. Results remain strings. Queries do not activate windows.

Every wait and activation requires an integer timeout in milliseconds, from 0 to 3,600,000. Zero performs an immediate check. Waits poll approximately every 20 ms while processing cancellation and tray messages. A timeout produces a source-file/line error and stops the script; subsequent actions do not execute. Ordinary hotkeys still follow the busy-script rules below. The selector and timeout are evaluated once on entry; matching windows are queried again while waiting. `winactivate` pins its initially selected window, fails immediately if none exists, and fails if that window closes. Use `winwait` first when an application may not have opened yet.

Windows can [deny foreground activation](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setforegroundwindow). Senda reports a timeout if it cannot confirm activation; it does not bypass that restriction. Success confirms focus at that moment, not a focus lock: another app or the user can change it before later input. Input commands still target the foreground application. `winwait` only establishes window visibility, not that the application has finished loading its controls.

```text
winwait("exe:notepad.exe", 5000)
winfind(editor, "exe:notepad.exe")
winactivate("id:${editor}", 2000)
winactive(focused, "id:${editor}")
print("Notepad focused: ${focused}")
```

See [window-hotkey.senda](../examples/window-hotkey.senda) for a hotkey that targets Notepad. Literal selectors and query destinations are validated by `--check`; dynamic selectors and timeouts are validated when executed. Syntax checking does not inspect or activate desktop windows.

## Hotkeys and stopping a script

Hotkeys must be declared at the top level. All hotkeys are registered before top-level statements run. A registration failure, such as a shortcut already in use, stops execution with an error. Once top-level statements finish, scripts without hotkeys exit; scripts with hotkeys remain active.

```text
hotkey("^!g") {
  send("Hello from Senda!")
  key("Enter")
}

hotkey("^!q") {
  exit()
}
```

Ordinary hotkeys are dropped while another block is executing; they are not queued. An accepted ordinary hotkey waits for its triggering keys to be released before running its body. If the keys remain held for more than five seconds, the script stops with an error.

A hotkey whose body contains **only `exit`** is an interrupt shortcut. It can stop a busy loop, a `sleep`, or another running hotkey without waiting for key release. Putting other statements beside `exit`, or calling a function containing `exit`, makes the hotkey ordinary again. Comments and blank lines do not count as statements.

Ctrl+C in the script's attached console cancels execution and returns exit code 130. Successful completion or `exit` returns 0; script errors return 1. Script shutdown attempts to release all keys held through `keydown` and unregister its hotkeys. Forced process termination cannot guarantee cleanup. Cancellation is cooperative: it is observed between statements and loop iterations and during `sleep`; a synchronous Windows operation must return before execution can stop.

## Validation and limits

`--check` loads the entry file and its included source files, then validates statement syntax, block placement, arithmetic grammar, literal keys, function definitions and calls, result destinations, argument counts, and valid placement of `return`, `break`, and `continue`. It does not execute a script, resolve runtime variable values, check whether a hotkey is available, or verify desktop access. Parse and runtime script diagnostics identify the source file and line.

- Block nesting is limited to 64 levels.
- Active function calls are limited to 64 levels, including recursive calls.
- Nested parentheses and unary operators in arithmetic and conditions are limited to 64 levels.
- Source loading accepts regular files only and is limited to 32 simultaneously active files, 256 unique files, 16 MiB per file, and 64 MiB total.
- `repeat` is limited to 10,000 iterations per entry; `while` can run until its condition changes, `break`, or cancellation.

Version 0.6.9 has string variables, numeric arithmetic conversion, string-returning functions, source inclusion, compact chord aliases, optional parentheses on automation/output commands, Boolean combinations of comparisons, arithmetic on either side of a condition comparison, and basic window queries/activation/waits. It does not yet have a typed value system, arrays, objects, classes, module namespaces/imports, optional or variadic parameters, closures, hotstrings, GUI construction, broader window management, control automation, image search, COM, or DLL calls. It does not run AutoHotkey scripts.
