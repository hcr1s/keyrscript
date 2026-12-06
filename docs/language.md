# Senda language reference (0.6.4)

Senda runs UTF-8 `.senda` files on Windows. After installing the per-user file association, double-click a script to run it without a console window. Its tray icon displays the script name; double-click the icon to show the terminal, or right-click for **Show terminal**, **Edit script**, and **Exit Senda**. The terminal is a read-only view of recent `print` output (up to 65,536 characters) and can be closed without stopping the script. Script failures appear in a Windows dialog. Run `senda script.senda` from a terminal to execute it with console diagnostics, or `senda --check script.senda` to validate it without performing automation actions. This reference describes the implemented language; syntax can still change before 1.0.

## Syntax choices

Senda accepts these equivalent forms, so new scripts can use familiar Luau-like calls and blocks while older scripts keep working:

| Luau-inspired form | Existing Senda form |
| --- | --- |
| `print("Hello")` | `print "Hello"` |
| `local name = "Ada"` | `let name "Ada"` |
| `count = count + 1` | `calc count count + 1` |
| `if count >= 3 then ... end` | `if ${count} >= 3 { ... }` |
| `function greet(name) ... end` | `function greet name { ... }` |
| `local result = greet(name)` | `call greet ${name} -> result` |
| `hotkey("Ctrl+Alt+G") do ... end` | `hotkey Ctrl+Alt+G { ... }` |

The new call form accepts quoted strings, numbers, Boolean words `true`/`false`, and bare variable names as arguments. A bare name in `print(name)` reads the variable; the older `print name` prints the word `name`. Arithmetic in a call, such as `print(2+2)`, is rejected: assign it first, then call `print(result)`. Function return values can be captured with `local result = greet(name)`. Nested calls, multiple return values, Luau tables, and general Luau expressions are not implemented. `local` uses Senda's existing scope: assignments inside a function are call-local, while assignments at the top level, including inside hotkeys and loops, are script globals. Names remain case insensitive.

AHK-style hotkeys accept the common `^` (Ctrl), `!` (Alt), `+` (Shift), and `#` (Win) modifiers. For example, `^!g::{ ... }` is the same chord as `hotkey("Ctrl+Alt+G") do ... end`; `^!q::exit` is a one-line hotkey. These are Senda actions, not full AHK syntax: hook modifiers, context-sensitive hotkeys, hotstrings, AHK `Send` key escapes, and AHK script execution are still unsupported. See [the AHK-style example](../examples/hotkey-ahk.senda).

## Statements, strings, and comments

Each nonempty line contains one statement. In the older command form, separate arguments with whitespace. Commands, variable names, and function names are case insensitive. Names start with an ASCII letter or underscore and contain only ASCII letters, digits, or underscores.

Double quotes group an argument containing spaces or an empty string. Supported escapes inside strings are `\n`, `\t`, `\"`, and `\\`. A closing quote in the older form must be followed by whitespace, a comment, or the end of the line. `#` and `--` start comments outside quoted strings. A semicolon starts an AHK-style comment at the beginning of a line or after whitespace. Quoted `"{"`, `"}"`, and `"#"` are ordinary text.

Older block headers end with a separate `{` token and close with `}` on its own line. Luau-inspired `if ... then`, `while ... do`, `repeat(count) do`, `function name(args)`, and `hotkey("chord") do` blocks close with `end`. Their bodies start on the next line. A Luau-inspired `else` appears before the matching `end`, on its own line. A closing `}` cannot close an `end` block, and vice versa. AHK-style `chord::{` blocks close with `}`.

```text
print "{ # ordinary text }" # comment
let path "C:\\work\\notes.txt"
```

## Variables and arithmetic

All stored values are strings. `let` creates or replaces a variable; it does not evaluate arithmetic. `local name = "Ada"` and `name = "Ada"` are assignment spellings with Senda's existing scope. A numeric expression on the right, such as `count = count + 1`, evaluates like `calc count count + 1`. `${name}` substitutes a variable's value into an older-form argument or a quoted string. Bare names in parenthesized calls and Luau-inspired conditions read variables. An undefined variable is an error. Substitution does not recursively expand text contained in a variable.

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

`if` and `while` take exactly three arguments: a left value, a comparison operator, and a right value. The older form uses `${name}` substitutions; `if count >= 3 then` and `while count < 10 do` read bare variable names. A condition does not evaluate arithmetic; assign a calculation first.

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

Define a function at the top level using `function greet(name) ... end` or `function greet name { ... }`. Call it with `greet(name)` or `call greet ${name}`. Definitions can appear before or after their calls. Function names must be unique, parameter names must be unique within a function, and each call must supply exactly the declared number of arguments.

Arguments are strings, with substitutions evaluated in the caller's scope before the callee receives them. Calls can appear inside functions, loops, conditions, and hotkeys. Functions may call themselves.

`return` ends the current function immediately, including from inside its nested loops. It accepts zero or one string argument. `return "Hello ${name}"` returns a substituted string; in a Luau-inspired function, `return name` returns the variable. Bare `return` and reaching the closing brace or `end` return the empty string. Return arguments do not evaluate arithmetic: calculate a value first, then return the result. `return` is valid only inside a function.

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

Key names use Windows virtual-key names compatible with the earlier runtime, such as `Enter`, `Tab`, `F6`, `A`, `D1`, `ControlKey`, and `ShiftKey`. The modifier prefixes in chords differ from standalone key names: use `Ctrl+A` for a chord and `keydown ControlKey` to hold Control. Mouse button names are not accepted as keyboard keys. `key`, `keydown`, `keyup`, and `hotkey` require literal key names; `${name}` substitution is not supported for these arguments. The parser validates them before execution.

## Hotkeys and stopping a script

Hotkeys must be declared at the top level. All hotkeys are registered before top-level statements run. A registration failure, such as a shortcut already in use, stops execution with an error. Once top-level statements finish, scripts without hotkeys exit; scripts with hotkeys remain active. `hotkey("Ctrl+Alt+G") do ... end`, `hotkey Ctrl+Alt+G { ... }`, and `^!g::{ ... }` use the same runtime registration and limits.

```text
hotkey("Ctrl+Alt+G") do
  send("Hello from Senda!")
  key("Enter")
end

hotkey("Ctrl+Alt+Q") do
  exit
end
```

Ordinary hotkeys are dropped while another block is executing; they are not queued. An accepted ordinary hotkey waits for its triggering keys to be released before running its body. If the keys remain held for more than five seconds, the script stops with an error.

A hotkey whose body contains **only `exit`** is an interrupt shortcut. It can stop a busy loop, a `sleep`, or another running hotkey without waiting for key release. Putting other statements beside `exit`, or calling a function containing `exit`, makes the hotkey ordinary again. Comments and blank lines do not count as statements.

Ctrl+C in the script's attached console cancels execution and returns exit code 130. Successful completion or `exit` returns 0; script errors return 1. Script shutdown attempts to release all keys held through `keydown` and unregister its hotkeys. Forced process termination cannot guarantee cleanup. Cancellation is cooperative: it is observed between statements and loop iterations and during `sleep`; a synchronous Windows operation must return before execution can stop.

## Validation and limits

`--check` loads the entry file and its included source files, then validates statement syntax, block placement, arithmetic grammar, literal keys, function definitions and calls, result destinations, argument counts, and valid placement of `return`, `break`, and `continue`. It does not execute a script, resolve runtime variable values, check whether a hotkey is available, or verify desktop access. Parse and runtime script diagnostics identify the source file and line.

- Block nesting is limited to 64 levels.
- Active function calls are limited to 64 levels, including recursive calls.
- Nested parentheses and unary operators in arithmetic are limited to 64 levels.
- Source loading accepts regular files only and is limited to 32 simultaneously active files, 256 unique files, 16 MiB per file, and 64 MiB total.
- `repeat` is limited to 10,000 iterations per entry; `while` can run until its condition changes, `break`, or cancellation.

Version 0.6.4 has string variables, numeric arithmetic conversion, string-returning functions, source inclusion, Luau-inspired syntax forms, and AHK-style simple hotkey spellings. It does not yet have a typed value system, Boolean expression operators such as `and`/`or`, arrays, objects, classes, module namespaces/imports, optional or variadic parameters, closures, hotstrings, GUI construction, window/control automation, image search, COM, or DLL calls. It cannot run complete Luau or AutoHotkey scripts.
