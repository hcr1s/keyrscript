# KeyRScript language reference (0.4.0)

KeyRScript runs UTF-8 `.krs` files on Windows. Run `keyrscript script.krs` to execute a script or `keyrscript --check script.krs` to validate it without performing automation actions. This reference describes the implemented language; syntax can still change before 1.0.

## Statements, strings, and comments

Each nonempty line contains one statement. Separate arguments with whitespace. Commands, variable names, and function names are case insensitive. Names start with an ASCII letter or underscore and contain only ASCII letters, digits, or underscores.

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

Assignments outside functions, including inside hotkey and loop blocks, update globals. Each function call has its own local variables. Within a function, `let` and `calc` always write locally, even when a global has the same name. Reads first use that function's locals, then globals. A function cannot read its caller's locals or change globals directly. Blocks within a function share that call's local scope.

## Conditions and loops

`if` and `while` take exactly three arguments: a left value, a comparison operator, and a right value. Arguments can contain `${name}` substitutions. A condition does not evaluate arithmetic; use `calc` first.

| Operator | Comparison |
| --- | --- |
| `==`, `!=` | Exact, case-sensitive string equality or inequality. `2` and `2.0` are different strings. |
| `<`, `<=`, `>`, `>=` | Numeric ordering. Both operands must contain finite numbers. |

If the expanded left operand is `clipboard` (case insensitive), the condition reads the current clipboard text. This also applies to a quoted `"clipboard"` operand.

```text
if ${count} >= 3 {
  print "Three or more"
}
else {
  print "Fewer than three"
}
```

`repeat count {` runs a block a fixed number of times; the integer count is evaluated once when entering the loop and must be from 0 to 10,000. `while left operator right {` reevaluates its condition, including variable substitutions and clipboard access, before every iteration. There is no iteration limit on `while`.

`break` leaves the nearest enclosing loop. `continue` skips to that loop's next iteration. Both statements are valid only inside a loop in the same function or top-level scope; a called function cannot break its caller's loop. Loops yield periodically so cancellation remains responsive, including loops with empty bodies.

## Functions

Define a function at the top level using `function name parameter ... {` and invoke it with `call name argument ...`. Definitions can appear before or after their calls. Function names must be unique, parameter names must be unique within a function, and each call must supply exactly the declared number of arguments.

Arguments are strings, with substitutions evaluated in the caller's scope before the callee receives them. Calls can appear inside functions, loops, conditions, and hotkeys. Functions may call themselves. `return` ends the current function immediately, including from inside its nested loops. Reaching the closing brace also returns. Functions do not return values in this version, and `return` takes no argument.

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

Key names use Windows virtual-key names compatible with the earlier runtime, such as `Enter`, `Tab`, `F6`, `A`, `D1`, `ControlKey`, and `ShiftKey`. The modifier prefixes in chords differ from standalone key names: use `Ctrl+A` for a chord and `keydown ControlKey` to hold Control. Mouse button names are not accepted as keyboard keys. `key`, `keydown`, `keyup`, and `hotkey` require literal key names; `${name}` substitution is not supported for these arguments. The parser validates them before execution.

## Hotkeys and stopping a script

Hotkeys must be declared at the top level. All hotkeys are registered before top-level statements run. A registration failure, such as a shortcut already in use, stops execution with an error. Once top-level statements finish, scripts without hotkeys exit; scripts with hotkeys remain active.

```text
hotkey Ctrl+Alt+G {
  send "Hello from KeyRScript!"
  key Enter
}

hotkey Ctrl+Alt+Q {
  exit
}
```

Ordinary hotkeys are dropped while another block is executing; they are not queued. An accepted ordinary hotkey waits for its triggering keys to be released before running its body. If the keys remain held for more than five seconds, the script stops with an error.

A hotkey whose body contains **only `exit`** is an interrupt shortcut. It can stop a busy loop, a `sleep`, or another running hotkey without waiting for key release. Putting other statements beside `exit`, or calling a function containing `exit`, makes the hotkey ordinary again. Comments and blank lines do not count as statements.

Ctrl+C in the script's attached console cancels execution and returns exit code 130. Successful completion or `exit` returns 0; script errors return 1. Script shutdown attempts to release all keys held through `keydown` and unregister its hotkeys. Forced process termination cannot guarantee cleanup. Cancellation is cooperative: it is observed between statements and loop iterations and during `sleep`; a synchronous Windows operation must return before execution can stop.

## Validation and limits

`--check` validates statement syntax, block placement, arithmetic grammar, literal keys, function definitions and calls, argument counts, and valid placement of `return`, `break`, and `continue`. It does not execute a script, resolve runtime variable values, check whether a hotkey is available, or verify desktop access. Parse and runtime script diagnostics identify the source line.

- Block nesting is limited to 64 levels.
- Active function calls are limited to 64 levels, including recursive calls.
- Nested parentheses and unary operators in arithmetic are limited to 64 levels.
- `repeat` is limited to 10,000 iterations per entry; `while` can run until its condition changes, `break`, or cancellation.

Version 0.4.0 has string variables and numeric arithmetic conversion, but no typed value system, Boolean expression operators such as `and`/`or`, arrays, objects, classes, function return values, module imports, hotstrings, GUI construction, window/control automation, image search, COM, or DLL calls. It does not run AutoHotkey syntax and has no KeyR integration yet.
