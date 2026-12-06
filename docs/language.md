# Senda language reference (0.7.7)

Senda runs UTF-8 `.senda` files on Windows. After installing the per-user file association, double-click a script to run it without a console window. Its tray icon displays the script name; double-click the icon to show the terminal, or right-click for **Show terminal**, **Edit script**, and **Exit Senda**. The terminal is a read-only view of recent `print` output (up to 65,536 characters) and can be closed without stopping the script. Script failures appear in a Windows dialog. Run `senda script.senda` from a terminal to execute it with console diagnostics, or `senda --check script.senda` to validate it without performing automation actions. This reference describes the implemented language; syntax can still change before 1.0.

## Statements, strings, and comments

Each nonempty line contains one statement. Separate arguments with whitespace, or use parentheses and commas on automation/output commands: `print(name)`, `send("Hello")`, `sleep(delay)`, `move(x, y)`, and `winfind(editor, selector)`. Parentheses change the spelling of a command; they do not add arithmetic or nested function calls to command arguments. Function definitions, calls, assignments, conditions, and loops retain the forms documented below.

Commands, variable names, and function names are case insensitive. Names start with an ASCII letter or underscore and contain only ASCII letters, digits, or underscores. Variable names, parameters, and result destinations cannot be `true`, `false`, `and`, `or`, `not`, or `clipboard`. Declaration names, function names in `call`, and result destinations are unquoted names, not values to evaluate.

**A bare name reads a variable. Quoted text is literal.** Numeric values and `true`/`false` can be written without quotes; storage still uses strings. Unknown variable names are errors. This rule applies to assignments, output/automation arguments, function arguments and returns, loop counts, and conditions. Source paths in `include` and chords in top-level `hotkey` declarations remain static literals; use quotes for these too.

```text
let name "Ada"
let copy name
print(name)       # Ada
print("name")     # name
print("{name}")   # {name}
```

Double-quoted strings support `\n`, `\t`, `\"`, and `\\`. `#` starts a comment outside a quoted string, including directly after an argument. Quoted `"{"`, `"}"`, and `"#"` are ordinary text. Close quotes before the next separator: whitespace, a comma or closing parenthesis in a command call, an operator/parenthesis in a condition, a comment, or the end of the line.

For mixed text, explicitly use a formatted string: `f"Hello {name}!"`. Fields contain a single variable name, not an expression. `{{` and `}}` produce literal braces. Formatting reads each variable in the current scope and never evaluates its contents as source or recursively formats it. Ordinary `"{name}"` stays literal. For example, `f"{{name}}={name}"` produces `{name}=Ada`. An unmatched brace or invalid field is a syntax error, including in an unused branch. Undefined fields fail only when evaluated. The lowercase `f` must touch the opening quote. Formatted strings work wherever a runtime string argument or condition value is accepted, including `return` and window selectors.

Block headers end with `{`. Put the closing `}` on its own line. Block bodies cannot appear on the header line. `else {` belongs on a new line after the preceding `}`; blank lines and comments may appear between them.

## Script arguments, paths, and environment

Run `senda script.senda "two words" item` to pass arguments. Everything after the script path is data, including flags such as `--check`. Use `senda -- script.senda arguments...` to stop interpreter-option parsing before the path. `--check` still accepts exactly one script path and never executes it. For the GUI launcher use `senda-run.exe --launch script.senda arguments...`; double-clicked scripts ordinarily receive no arguments. Shell quoting determines what reaches Senda; quote arguments containing spaces using your shell's rules.

| Command | Behavior |
| --- | --- |
| `argcount(count)` | Store the number of script arguments, excluding the executable and script path. |
| `arg(value, index)` | Store an argument by its 1-based integer index. Empty arguments remain empty; a missing index is an error. |
| `scriptpath(path)` | Store the absolute, lexically normalized entry-script path. |
| `scriptdir(folder)` | Store its parent directory. |
| `workdir(folder)` | Store the process's current working directory. |
| `setworkdir(folder)` | Change this process's working directory to an existing directory. Relative paths resolve from its current working directory; empty/NUL-containing paths and inaccessible/nonexistent directories fail. |
| `envget(value, name)` | Read a named environment variable from this process, returning empty text if absent. |
| `envexists(found, name)` | Store `true` if the name exists, including an empty value, otherwise `false`. |
| `envset(name, value)` | Set a process environment variable. An empty value is stored as empty text. |
| `envdelete(name)` | Remove a process environment variable. Deleting an absent name is harmless. |

Query destinations follow ordinary local/global scope. Inputs accept quoted text, bare variables, and formatted strings; argument contents are copied as data and are not expanded or interpreted. `arg` accepts indices from 1 through 2,147,483,647 and reports a source diagnostic when that argument does not exist. Scripts can use `argcount` before reading optional inputs.

Script paths remain anchored to the entry file even inside included sources, functions, or after `setworkdir`. The path is not a guarantee of physical-file identity: filesystem links may have other names. The working directory is inherited at startup; Senda does not automatically change it to the script directory. Includes are loaded relative to their containing files before execution, so runtime directory changes do not redirect them. Working-directory changes affect the Senda process and relative runtime operations, not the invoking shell.

Environment names are case insensitive on Windows, must be nonempty, and cannot contain `=` or NUL. Senda limits names and values to 32,767 UTF-16 code units; invalid Unicode and OS failures are errors. Values may be empty but cannot contain NUL. `envexists` distinguishes absence from empty text. Windows APIs [read the process environment](https://learn.microsoft.com/en-us/windows/win32/api/processenv/nf-processenv-getenvironmentvariablew) and [update that process only](https://learn.microsoft.com/en-us/windows/win32/api/processenv/nf-processenv-setenvironmentvariablew): these commands do not persist settings or change your shell, other running programs, or system/user environment settings. Later child processes can inherit the resulting environment, subject to their launch mechanism. Environment enumeration/expansion, persistent settings, and broader system information remain missing.

```text
argcount(count)
if count > 0 {
  arg(name, 1)
  print(f"Hello {name}")
}
scriptdir(folder)
setworkdir(folder)
```

See [arguments.senda](../examples/arguments.senda).

## Variables and arithmetic

All stored values are strings. `let` creates or replaces a variable from one value; it does not evaluate arithmetic. Use bare names to copy or pass values and `calc` for calculations:

```text
let name "Ada"
let count 4
print(f"Hello {name}")
calc total (count + 1) * 2
print(total)
```

`calc name expression` evaluates arithmetic and stores its result as an invariant numeric string. Use bare variable names: `calc count count + 1`. Expressions support `+`, `-`, `*`, `/`, `%`, unary `+` and `-`, and parentheses. Multiplication, division, and remainder bind more tightly than addition and subtraction; operators at the same precedence evaluate from left to right. Numeric literals accept a decimal point and scientific notation, such as `.5`, `2.25`, and `1e3`. Formatted strings are not arithmetic expressions.

Arithmetic uses finite IEEE 754 double values, so decimal results may include rounding error. Variables used in arithmetic must contain numbers. Division or remainder by zero, nonnumeric operands, and nonfinite results are runtime errors. `--check` validates syntax without reading variables or calculating: `calc value 1 / 0` passes syntax checking and fails when executed.

Assignments outside functions, including inside hotkey and loop blocks, update globals. Each function call has its own local variables. Within a function, `let` and `calc` always write locally, even when a global has the same name. Reads first use that function's locals, then globals. A function cannot read its caller's locals or change globals directly. Blocks within a function share that call's local scope. A captured function result is assigned in the caller's scope: local when the caller is a function, global otherwise.

## Math functions in expressions

Built-in math calls work inside `calc`, `if`, and `while`, including nested calls and arithmetic arguments. Names are case insensitive. Arguments use commas; parentheses are required for calls. Existing variable and user-defined function names are unchanged: `abs` reads a variable, `abs(value)` calls the built-in, and `call abs value` still calls a user function if one is defined.

```text
let width 12
let height 5
calc diagonal sqrt(pow(width, 2) + pow(height, 2))
if abs(diagonal-13) < 0.000001 {
  print("Matched")
}
```

| Function | Behavior |
| --- | --- |
| `abs(x)` | Absolute value. |
| `ceil(x)`, `floor(x)` | Round toward positive or negative infinity. |
| `trunc(x)` | Remove the fractional part, toward zero. |
| `round(x [, digits])` | Round to the nearest value, with ties away from zero. Digits default to 0; an integer from -15 through 15 selects decimal places. Negative digits round tens, hundreds, etc. |
| `sqrt(x)` | Square root; negative inputs fail. |
| `pow(x, y)` | Raise x to y. Non-real or infinite results fail; `pow(0,0)` returns 1. |
| `min(x, y, ...)`, `max(x, y, ...)` | Smallest/largest of 2 to 64 numeric arguments. |
| `sin(x)`, `cos(x)`, `tan(x)` | Trigonometric functions with angles in radians. |
| `asin(x)`, `acos(x)`, `atan(x)` | Inverse trigonometric functions, returning radians. `asin` and `acos` require -1 through 1. |
| `exp(x)`, `log(x)`, `log10(x)` | Exponential, natural logarithm, and base-10 logarithm. Logarithms require positive inputs. |

Arguments/results use the same finite double arithmetic as `calc`. Invalid domains and overflow produce source diagnostics; underflow may round to zero. `round` performs binary floating-point scaling, so a decimal that is not represented exactly may round differently from exact decimal arithmetic. Results use ordinary numeric formatting, without fixed trailing decimal places. Transcendental results are approximate; use a tolerance when comparing them. These functions do not introduce a separate decimal or integer type.

`--check` validates function names, argument counts, separators, and nesting without calculating. Short-circuited conditions likewise validate unused calls but do not evaluate their arguments or results: `true or sqrt(-1) > 0` succeeds, while `true or unknown(1) > 0` is a syntax error. Calls share the existing 64-level expression nesting limit. User-defined function calls, text command calls, and arbitrary callbacks inside expressions are still missing.

See [math.senda](../examples/math.senda) for a runnable example.

## Errors and cleanup

Use `try` to protect runtime operations, `catch name` to handle an error, and `finally` for cleanup on ordinary completion or error propagation. `throw(message)` raises an error with the current source file and line; the whitespace form `throw message` also works. The value may be quoted text, a variable, or a formatted string.

```text
let result "unchanged"
try {
  calc result sqrt(-1)
}
catch problem {
  print(f"Calculation failed: {problem}")
}
finally {
  print(f"Result: {result}")
}
print("Continuing")
```

A `try` must have a `catch`, a `finally`, or both. Each block uses the existing brace syntax, with closing braces on their own lines. The catch/finally blocks must immediately follow the associated try at the same nesting level, allowing blank lines/comments between them. At most one catch and one finally are allowed, and catch must come first. There is no try/else form.

`catch name` requires an unquoted variable name. It stores the complete diagnostic as a string, including the original source file/line, in the current function/global scope. It runs only if the protected body raises a runtime error; on success it leaves that variable untouched. Execution resumes after the whole try/catch/finally sequence when the error is handled. Errors from called functions propagate to the caller's handler after the callee's local scope is removed. Errors raised inside a catch are not recaught by that same catch; an enclosing try can handle them.

`finally` runs after ordinary completion, a handled/unhandled runtime error, `return`, `break`, or `continue`. A pending return value is evaluated before cleanup runs. An error in finally replaces the pending error or control-flow transfer and can be caught by an outer try. A return cannot leave a finally block; break/continue may target only loops nested inside that finally. Calling a function that returns normally from within cleanup is allowed.

**Stopping takes precedence over cleanup.** `exit`, the stop hotkey, tray exit, and console cancellation do not enter pending finally blocks and can interrupt one already running. A forced process termination also cannot guarantee cleanup. Senda still attempts its own held-input release during normal runtime shutdown. This behavior matches the distinction between ordinary cleanup and direct termination described in [AutoHotkey's finally documentation](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/Finally.htm).

Only runtime errors can be caught. Syntax errors, invalid function calls discovered while loading, and source/include loading failures happen before execution. Error handling does not roll back earlier actions or restore clipboard/environment/window state automatically. Use explicit cleanup where appropriate. Catch values are currently strings; typed error objects, filtered/multiple catches, original-error rethrow, and unhandled-error callbacks remain missing.

See [errors.senda](../examples/errors.senda) for a safe runnable example.

## Timers

`settimer(functionName, period)` schedules a top-level function with no parameters. The name is a quoted string, a variable containing a name, or a formatted string. Names are case insensitive. Period is a required integer in milliseconds from -3,600,000 through 3,600,000:

- Positive: run repeatedly, with that delay between the end of one callback and the next due time.
- Negative: run once after the absolute value of the delay.
- Zero: cancel that function's timer. Canceling an inactive timer is harmless; the function must still exist and take no parameters.

```text
settimer("tick", 1000)
settimer("finish", -5000)

function tick {
  print("Tick")
}

function finish {
  settimer("tick", 0)
  print("Finished")
}
```

There is one timer per callback name, with at most 256 active timers. Setting an existing timer replaces its mode/period and resets its due time. It does not invoke the callback immediately. A one-shot is removed before invocation, so its function can schedule itself again. A repeating callback can cancel or replace its own timer; the scheduler preserves that update. Callback return values are ignored, and each invocation gets a fresh local scope with the same global-read rules as an ordinary function call.

Timers are cooperative: callbacks run only when no top-level block, hotkey, or other callback is executing. They do not interrupt `sleep`, waits, functions, or loops in a busy script. An overdue timer runs once when the interpreter becomes idle; missed intervals do not create a backlog. At most one due callback is dispatched per message-pump pass. The earliest due timer is selected first; ties use case-insensitive callback-name order. Callbacks do not nest or run concurrently. Windows scheduling and the approximately 10 ms idle polling interval can delay execution, so these timers are not precise real-time scheduling.

Active timers keep the script alive after top-level execution, including scripts with no hotkeys. Once no timers or hotkeys remain, it exits automatically. Exit, tray exit, and the stop hotkey can interrupt a running callback. Uncaught callback errors stop the script with the callback's file/line diagnostic; handle recoverable errors inside the callback using `try/catch`. A try block around `settimer` cannot catch a future callback error.

Literal callback names and zero-parameter requirements are validated before execution, including across included sources. Dynamic names and period values are validated at runtime before changing the schedule. Priorities, automatic interruption of other script work, bound arguments, function objects, and callbacks for arbitrary Windows messages remain missing. The positive/negative/zero convention is familiar from [AutoHotkey SetTimer](https://github.com/AutoHotkey/AutoHotkeyDocs/blob/v2/docs/lib/SetTimer.htm); Senda's scheduling and callback representation differ.

See [timers.senda](../examples/timers.senda).

## Text processing

Text commands write their result to the first argument, an unquoted variable name. They use the same local/global scope as `let`; the destination may also be an input. Inputs are evaluated before assigning the result. Quoted text, bare variables, and formatted strings all work. Parentheses are optional. These are commands, so they cannot yet be nested inside expressions or other calls.

| Command | Behavior |
| --- | --- |
| `strlen(size, text)` | Count Unicode code points. |
| `substr(part, text, start [, count])` | Extract from a 1-based position. Negative positions count from the end (`-1` is the last code point); zero is an error. Omitted count means the rest of the text. |
| `strfind(position, text, search [, start])` | Find the first exact, case-sensitive occurrence at or after the 1-based start (default 1). Return its position, or `0` if absent. |
| `strreplace(result, text, search, replacement)` | Replace all exact, case-sensitive, nonoverlapping occurrences, scanning left to right. Replacement text is not searched again. An empty replacement removes matches. |
| `trim(result, text)` | Remove leading/trailing ASCII spaces, tabs, carriage returns, line feeds, vertical tabs, and form feeds. Preserve interior whitespace and other Unicode spacing characters. |
| `strlower(result, text)`, `strupper(result, text)` | Convert case with Windows invariant-locale mapping. |

Positions and counts refer to Unicode code points, not UTF-8 bytes or UTF-16 code units. An emoji such as `😀` counts as one. Combining marks and joined emoji sequences can contain several code points; these commands do not count user-perceived grapheme clusters. Search and replacement do not normalize Unicode, so composed and decomposed spellings remain different.

`substr` accepts start positions from -2,147,483,647 to 2,147,483,647, excluding zero. A negative start before the beginning clamps to the beginning; a positive start after the end returns empty text. Count must be an integer from 0 to 2,147,483,647 and is clipped to the remaining text. `strfind` starts must be positive integers in the same upper range; a start past the end returns `0`. Empty search text is an error for both search and replacement. Numeric arguments use the ordinary strict integer rules: `1.5`, `1.0`, and `1e1` are not integer spellings.

Case conversion uses [LCMapStringEx](https://learn.microsoft.com/en-us/windows/win32/api/winnls/nf-winnls-lcmapstringex) with an invariant locale rather than the user's locale. Unicode mappings come from Windows and can vary with its Unicode data version. Conversion can change the number of characters. This is not a case-insensitive search mode.

Each text input and result is limited to 32 MiB of UTF-8 data. Invalid UTF-8, invalid numeric arguments, empty search values, or oversized results produce source-file/line diagnostics before updating the destination. Text operations run synchronously; stop requests are processed after the command returns. Splitting into collections, regular expressions, and numeric/date formatting are still missing.

```text
let name "  Ada Lovelace  "
trim(name, name)
substr(first, name, 1, 3)
strupper(first, first)
print(first) # ADA
```

See [text.senda](../examples/text.senda) for a complete example.

## Migrating scripts from 0.6.x

Bare text that forms a name now means a variable: replace `let name Ada` with `let name "Ada"`, and `print ready` with `print("ready")`. Quote single key names, for example `key("Enter")`. Conditions now tokenize arithmetic operators even without spaces: `count-1` is subtraction, so quote text such as `"file-name"`. Quoted `"clipboard"` is now ordinary text; only the bare left comparison operand `clipboard` triggers the special clipboard query. Reserved variable names listed above must be renamed.

The old `${name}` substitution remains supported in ordinary quoted/unquoted runtime values and conditions for compatibility; it is no longer necessary for variable access. It remains the one legacy exception to ordinary quoted text being literal. Prefer `name` for a standalone value and `f"Hello {name}"` for mixed text. Formatted strings use only the new brace rules, so `f"${name}"` contains a literal dollar sign followed by the value. Old include paths and static hotkey chords still cannot contain variable substitutions.

Unquoted non-name tokens such as `Ctrl+Alt+G` and `id:0` are still accepted as legacy literals in command arguments. New scripts should quote text consistently. No automatic fallback turns an undefined bare name into a literal.

## Conditions and loops

`if` and `while` accept comparisons, arithmetic, Boolean combinations, and individual values. All forms use the same expression rules and the existing `{ ... }` blocks. `name` reads a variable. Quoted strings are literal; formatted strings explicitly insert values. Values stay data and cannot introduce operators or comments.

```text
let count 3
let name "Ada"
if (count+1)*2 >= 8 and not (name == "f" or name == "guest") {
  print("Matched")
}
```

Operator precedence, highest first: unary `+`/`-`; `*`/`/`/`%`; binary `+`/`-`; comparisons; `not`; `and`; `or`. Parentheses group either arithmetic or Boolean expressions. Operators are case insensitive. `and` and `or` short-circuit: the unused branch is parsed and validated but does not read variables or the clipboard, or perform calculations. Thus `if false and missing > 0 { ... }` does not read the missing variable.

| Operator | Meaning |
| --- | --- |
| `==`, `!=` | Exact, case-sensitive string equality. `2` and `2.0` remain different. Arithmetic results use the same numeric formatting as `calc`. |
| `<`, `<=`, `>`, `>=` | Numeric ordering; both values must contain finite numbers. |
| `+`, `-`, `*`, `/`, `%` | Finite double arithmetic, as in `calc`. Division or remainder by zero and nonfinite results are errors. |
| `not`, `and`, `or` | Boolean operations, yielding `true` or `false`. |

A value used by itself is false when it is empty, the word `false` (case insensitive), or a finite numeric zero such as `0`, `-0`, or `0.0`. Other nonempty values, including `true`, are true. This applies to quoted values and variable contents too. Storage still uses strings; these rules do not introduce typed Boolean variables.

Use bare variables throughout conditions: `count + 1` and `count+1` mean the same thing. Quote text, especially words such as `"and"`, `"or"`, and `"not"` or strings containing arithmetic punctuation.

The special bare left comparison operand `clipboard` reads the current clipboard text. Each evaluated comparison reads it once, and skipped comparisons do not read it. Quoted `"clipboard"` and variables whose contents are `clipboard` remain ordinary text.

```text
if count >= 3 {
  print "Three or more"
}
else {
  print "Fewer than three"
}

while count > 0 and not false {
  calc count count - 1
}
```

`repeat count {` runs a block a fixed number of times; the integer count is evaluated once on entry and must be from 0 to 10,000. `while` reevaluates its entire condition before each iteration. `break` leaves the nearest loop; `continue` starts its next iteration. Both must be in a loop in the same function or top-level scope. Loops yield periodically so cancellation stays responsive.

`--check` validates the whole expression, including skipped branches, without evaluating it. Chained comparisons such as `1 < x < 3` are rejected; write `x > 1 and x < 3`. Parentheses, unary signs, and `not` share a limit of 64 nested levels. Function calls and collections in conditions are still unsupported.

## Functions

Define a function at the top level using `function name parameter ... {` and invoke it with `call name argument ...`. Definitions can appear before or after their calls. Function names must be unique, parameter names must be unique within a function, and each call must supply exactly the declared number of arguments.

Arguments are string values; bare variable references and formatted strings are evaluated in the caller's scope before the callee receives them. Calls can appear inside functions, loops, conditions, and hotkeys. Functions may call themselves.

`return` ends the current function immediately, including from inside its nested loops. It accepts zero or one string argument. `return f"Hello {name}"` returns a substituted string; bare `return` and reaching the closing brace return the empty string. Return arguments do not evaluate arithmetic: calculate a value first, then use `return result`. `return` is valid only inside a function.

Use `call function arguments ... -> destination` to capture a returned string. The destination must be a variable name, not a substitution. It is created or replaced in the caller's scope after the callee returns. A call without `-> destination` discards the result. The destination is not passed as a function argument.

Only an unquoted, standalone `->` token in a call marks the result destination. Quote `"->"` to pass those characters as an ordinary argument. For example, `call echo "->" -> symbol` passes one argument and captures the result in `symbol`.

```text
call double 21 -> answer
print f"Answer: {answer}"

function double value {
  calc result value * 2
  return result
}
```

This example makes no changes to the desktop and prints `Item 1: 2`, `Item 3: 6`, and `Finished` on separate lines:

```text
let limit 4
call report limit
print "Finished"

function report limit {
  let index 0
  while index < limit {
    calc index index + 1
    if index == 2 {
      continue
    }
    if index == 4 {
      break
    }
    calc doubled index * 2
    print f"Item {index}: {doubled}"
  }
  return
}
```

## Including source files

`include "relative/path.senda"` loads another script file into the same program. It is allowed only at the top level and takes one literal, nonempty path. Paths cannot contain NUL or variable substitutions; formatted strings are not accepted. A relative path is resolved from the directory of the file containing the `include`, not the process's current working directory. Forward slashes avoid escaping Windows backslashes inside quoted paths.

Each physical file is included only once, using its canonical identity; repeating an include does not repeat its top-level statements. An include that reaches a file still being loaded is a cycle and is rejected. Included files share the program's global variables and function definitions; inclusion does not create a module namespace or private scope. Top-level statements are inserted where the include appears. Functions can be called before their definition, including a definition in a later included file.

`main.senda`:

```text
call greeting "Ada" -> message
print message
include "greetings.senda"
```

`greetings.senda`:

```text
function greeting name {
  return f"Hello {name}"
}
```

The entire source set is loaded and validated before any top-level statement executes. Sources must be regular files. Missing files, invalid UTF-8, include cycles, and duplicate function names therefore fail before the program prints output or performs automation. Diagnostics have the form `C:\path\file.senda: Line N: message`; a missing include is reported at its include statement. `--check` loads and validates the same source set without running it. Loading is limited to 32 simultaneously active files, 256 unique files, 16 MiB per file, and 64 MiB total source bytes.

See [include-demo.senda](../examples/include-demo.senda) and [greetings.senda](../examples/greetings.senda) for a runnable two-file example.

## Automation and output commands

| Statement | Meaning |
| --- | --- |
| `print "text"` | Write one line to standard output. |
| `send "text"` | Send Unicode text to the foreground application using Windows `SendInput`. A non-elevated script cannot inject input into an elevated target. |
| `key "Ctrl+Shift+S"` | Press and release a key chord, preserving keys already held by this script. Modifier prefixes are Ctrl (or Control), Alt, Shift, and Win. |
| `keydown "ShiftKey"` | Hold a key until `keyup` or normal script shutdown. Repeating `keydown` for the same held key has no effect. |
| `keyup "ShiftKey"` | Send a key release and remove that key from the script's held-key set. |
| `sleep 500` | Wait an integer number of milliseconds from 0 to 3,600,000. The wait can be cancelled. |
| `move 100 200` | Move the cursor to screen coordinates. Each coordinate must be an integer from -32,768 to 32,767. |
| `click` or `click()` | Left click at the cursor; `click("right")` chooses another button. |
| `mousedown "left"`, `mouseup "left"` | Hold/release a mouse button; held buttons are tracked for shutdown cleanup. |
| `scroll -3`, `scrollx 2` | Scroll vertically or horizontally by signed wheel ticks. |
| `moverel 10 -5` | Move relative to the cursor's current screen position. |
| `mousepos x y` | Store the current screen coordinates in two distinct variables. |
| `drag 400 300 500` | Drag from the current cursor position to `(400, 300)` over approximately 500 ms, using the left button. An optional fourth argument chooses a button. |
| `clipboard "text"` | Set Unicode clipboard text; `clipboard ""` clears it. Embedded NUL is rejected. UTF-16 data including its terminator is limited to 32 MiB for reads and writes. |
| `clipread text` | Read Unicode clipboard text into a variable, or an empty string if Unicode text is unavailable. |
| `clipwait 5000` | Wait up to 5,000 ms for Unicode text format to be available on the clipboard. |
| `keystate pressed "F6"`, `mousestate pressed "left"` | Store `true` or `false` for the current down state reported by Windows. |
| `keywait "F6" "up" 5000`, `mousewait "left" "down" 5000` | Wait for a key or button to reach the specified state, with a timeout. |
| `run "notepad.exe"` | Ask the Windows shell to open a program or document. This command accepts one path or target, not a separate command-line argument list. |
| `exit` | Stop the whole script, including from a function, and release its held keys and mouse buttons. |

Key names use Windows virtual-key names compatible with the earlier runtime, such as `Enter`, `Tab`, `F6`, `A`, `D1`, `ControlKey`, and `ShiftKey`. Chords accept named modifiers or compact symbols: `^` is Ctrl, `!` is Alt, `+` is Shift, and `#` is Win. Thus `^!q` means `Ctrl+Alt+Q`. A quoted chord may also have paired backticks, as in ``hotkey("`^!q`")``; the backticks are stripped from the chord. Modifier prefixes differ from standalone key names: use `key("^a")` for a chord and `keydown "ControlKey"` to hold Control. Mouse button names are not accepted as keyboard keys. `key`, `keydown`, and `keyup` accept variables and formatted strings; literal values are validated before execution and dynamic values are validated before any input is sent. Top-level `hotkey` declarations still require static literal chords; variables and formatted strings are not accepted.

## Input-state queries and waits

`keystate(destination, key)` and `mousestate(destination, button)` store the string `true` when Windows reports that key/button is currently down, otherwise `false`. Destinations are unquoted variable names and follow the current function/global scope rules. Key names use the existing single-key vocabulary; chords are not accepted. Mouse names and aliases are the same as mouse action commands. Key/button values may be quoted literals, variables, or formatted strings.

These commands use the high bit of [GetAsyncKeyState](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getasynckeystate), not its unreliable recently-pressed flag. They do not distinguish injected from physical keyboard events or expose toggle state. Mouse queries refer to the physical left/right buttons even when Windows swaps their logical mapping. Windows can return zero when desktop or privilege restrictions prevent access; Senda cannot distinguish that result from an up state. Controller input and a separate hook-based physical/logical state API remain missing.

`keywait(key, state, timeout)` and `mousewait(button, state, timeout)` accept `"up"` or `"down"` (case insensitive). Timeout is required, in integer milliseconds from 0 to 3,600,000. Zero checks once; an already-satisfied state returns immediately. Other waits poll approximately every 10 ms while processing stop/tray messages. A timeout stops the script with source-file/line diagnostics. These are state waits, not edge/event subscriptions: a very short press between polls may be missed. Arguments are evaluated once, and no input is injected.

```text
keystate(pressed, "F6")
if pressed {
  keywait("F6", "up", 5000)
  print("Released")
}
```

## Reading and waiting for clipboard text

`clipread(destination)` reads the current Unicode text into a variable in the current scope, using the existing UTF-8/UTF-16 conversion and 32 MiB read limit. No Unicode text format means an empty string. A busy clipboard, malformed text, or an access failure produces a source diagnostic and leaves the destination unchanged. The existing clipboard-open helper retries up to ten times with 50 ms intervals; a read is synchronous, so cancellation is observed after it returns. Reading does not clear or write the clipboard.

`clipwait(timeout)` polls Unicode text format availability without opening the clipboard or retrieving its contents. Timeout uses the same range and cancellation rules as input waits. It returns immediately if the format is already available, including an advertised empty text value. It does not wait for a change or guarantee that the contents will still exist when a later read occurs. Existing clipboard content may satisfy the wait; use an explicit clear only if replacing that content is intended.

```text
clipwait(5000)
clipread(text)
print(text)
```

Preserving/restoring all clipboard formats and clipboard-change callbacks are still missing. A string saved with `clipread` preserves text only; writing it later does not restore images or other formats.

## Mouse controls

All mouse commands accept the same whitespace or parenthesized forms and bare variables/formatted arguments as other runtime commands. Button names are case insensitive: `"left"`, `"right"`, `"middle"`, `"x1"`, and `"x2"`. AHK-style aliases `"LButton"`, `"RButton"`, `"MButton"`, `"XButton1"`, and `"XButton2"` work too. These are button values, not mouse-hotkey declarations. Literal button names are checked before execution; dynamic names are checked before input is sent.

`click()` presses and releases left; `click(button)` chooses a button. Repeat clicks with `repeat`. `mousedown(button)` holds a button, and repeating it for a button already held by this script sends no further press. `mouseup(button)` sends a release and removes the button from the held set; it can send a release even if this script did not hold it. `click` and `drag` reject a button already held by this script, rather than releasing it unexpectedly. Use `mousedown`, movement, and `mouseup` for a manually controlled drag.

`mousepos(x, y)` stores two decimal coordinate strings using the current function/global scope rules. Both destinations must be distinct unquoted variable names. They are assigned from a single cursor query; their existing contents are not evaluated. This command sends no input.

`move(x, y)` moves immediately to screen coordinates; `moverel(dx, dy)` queries the cursor and adds offsets before moving. Both accept integers from -32,768 to 32,767 per argument. Relative results must fit a signed 32-bit coordinate. These commands use the same Windows screen coordinate system as `mousepos`; window/client-relative coordinate modes are not implemented. Windows may [clamp the position](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setcursorpos) to the current cursor bounds, so reaching a requested coordinate is not guaranteed. Relative movement uses cursor positioning, not accelerated mouse-motion events.

`scroll(ticks)` uses positive ticks for up/away and negative ticks for down/toward. `scrollx(ticks)` uses positive ticks for right and negative ticks for left. Both accept integers from -10,000 to 10,000; zero sends no input. One tick is Windows' [120-unit wheel delta](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-mouseinput), not a fixed number of lines or pixels. The target application controls how far it scrolls.

`drag(x, y, milliseconds)` uses left by default; `drag(x, y, milliseconds, "right")` selects another button. Coordinates use the same limits as `move`; duration must be an integer from 0 to 60,000. All arguments are validated before pressing. The command starts at the current cursor, presses once, moves along a straight line with updates approximately every 10 ms, and releases at the end. Zero duration moves immediately while held. Timing is cooperative and approximate. Cancellation remains responsive through the existing stop hotkey/tray mechanism; ordinary hotkeys follow the busy-script rules. Cursor bounds, application behavior, and user movement can affect the actual path.

Script-held mouse buttons are released on normal completion, `exit`, runtime error, and cooperative cancellation. Cleanup is best effort if Windows refuses input; forced process termination cannot guarantee release. Senda tracks its own presses, not the physical state of buttons held by the user. Mouse input follows normal Windows routing; these commands do not lock focus or target a background window, and input restrictions such as target elevation still apply.

```text
let button "right"
click(button)
scroll(-3)
mousepos(startX, startY)
calc targetX startX + 80
calc targetY startY + 40
drag(targetX, targetY, 400)
```

[mouse-position.senda](../examples/mouse-position.senda) only reports coordinates. [mouse-drag.senda](../examples/mouse-drag.senda) installs a hotkey that performs a short drag.

## Window targeting and waits

Window commands accept a quoted selector, a bare variable containing a selector, or a formatted string such as `f"id:{editor}"`. Prefixes and matches are case insensitive using Windows ordinal comparison:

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
| `winactive focused f"id:{editor}"` | Store `true` if the foreground window matches, otherwise `false`. |
| `winwait "exe:notepad.exe" 5000` | Wait until a matching visible window exists. |
| `winwaitactive f"id:{editor}" 2000` | Wait until the foreground window matches. |
| `winwaitclose f"id:{editor}" 5000` | Wait until no visible window matches. Hiding a window also satisfies this wait. |
| `winactivate f"id:{editor}" 2000` | Select an existing matching window, request restoration if minimized, request activation, and confirm that this window is foreground and restored. |

All six commands also accept parentheses and commas, for example `winfind(editor, "exe:notepad.exe")`. Query destinations are literal variable names and follow the same local/global assignment rules as `let`; existing values are replaced. Results remain strings. Queries do not activate windows.

Every wait and activation requires an integer timeout in milliseconds, from 0 to 3,600,000. Zero performs an immediate check. Waits poll approximately every 20 ms while processing cancellation and tray messages. A timeout produces a source-file/line error and stops the script; subsequent actions do not execute. Ordinary hotkeys still follow the busy-script rules below. The selector and timeout are evaluated once on entry; matching windows are queried again while waiting. `winactivate` pins its initially selected window, fails immediately if none exists, and fails if that window closes. Use `winwait` first when an application may not have opened yet.

Windows can [deny foreground activation](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setforegroundwindow). Senda reports a timeout if it cannot confirm activation; it does not bypass that restriction. Success confirms focus at that moment, not a focus lock: another app or the user can change it before later input. Input commands still target the foreground application. `winwait` only establishes window visibility, not that the application has finished loading its controls.

```text
winwait("exe:notepad.exe", 5000)
winfind(editor, "exe:notepad.exe")
winactivate(f"id:{editor}", 2000)
winactive(focused, f"id:{editor}")
print(f"Notepad focused: {focused}")
```

See [window-hotkey.senda](../examples/window-hotkey.senda) for a hotkey that targets Notepad. Literal selectors and query destinations are validated by `--check`; dynamic selectors and timeouts are validated when executed. Syntax checking does not inspect or activate desktop windows.

## Hotkeys and stopping a script

Hotkeys must be declared at the top level. All hotkeys are registered before top-level statements run. A registration failure, such as a shortcut already in use, stops execution with an error. Once top-level statements finish, scripts with hotkeys or active timers remain active; otherwise they exit.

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

Ctrl+C in the script's attached console cancels execution and returns exit code 130. Successful completion or `exit` returns 0; script errors return 1. Script shutdown attempts to release all keys held through `keydown`, release script-held mouse buttons, and unregister its hotkeys. Forced process termination cannot guarantee cleanup. Cancellation is cooperative: it is observed between statements and loop iterations and during `sleep`; a synchronous Windows operation must return before execution can stop.

## Validation and limits

`--check` loads the entry file and its included source files, then validates statement syntax, block placement, arithmetic grammar, literal keys, function definitions and calls, result destinations, argument counts, handler ordering, and valid placement of `return`, `break`, and `continue`. It does not execute a script, resolve runtime variable values, check whether a hotkey is available, or verify desktop access. Parse and runtime script diagnostics identify the source file and line.

- Block nesting is limited to 64 levels.
- Active function calls are limited to 64 levels, including recursive calls.
- Nested parentheses and unary operators in arithmetic and conditions are limited to 64 levels.
- Source loading accepts regular files only and is limited to 32 simultaneously active files, 256 unique files, 16 MiB per file, and 64 MiB total.
- `repeat` is limited to 10,000 iterations per entry; `while` can run until its condition changes, `break`, or cancellation.

Version 0.7.7 has string variables, numeric arithmetic conversion, string-returning functions, source inclusion, compact chord aliases, optional parentheses on automation/output commands, Boolean combinations of comparisons, arithmetic on either side of a condition comparison, and basic window queries/activation/waits. It does not yet have a typed value system, arrays, objects, classes, module namespaces/imports, optional or variadic parameters, closures, hotstrings, GUI construction, broader window management, control automation, image search, COM, or DLL calls. It does not run AutoHotkey scripts.
