$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$exe = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\tests\build\senda.exe'))
if (-not (Test-Path -LiteralPath $exe)) { throw 'Run tests/smoke.ps1 first to build the executable.' }
$script:passed = 0

function Invoke-Script([string]$Name, [string]$Source, [switch]$Check) {
    $path = Join-Path ([IO.Path]::GetTempPath()) ('senda-language-' + [char]0xE9 + [guid]::NewGuid().ToString('N') + '.senda')
    $process = New-Object System.Diagnostics.Process
    $started = $false
    try {
        [IO.File]::WriteAllText($path, $Source, (New-Object System.Text.UTF8Encoding($false)))
        $process.StartInfo.FileName = $exe
        $process.StartInfo.Arguments = $(if ($Check) { '--check ' } else { '' }) + '"' + $path + '"'
        $process.StartInfo.UseShellExecute = $false
        $process.StartInfo.CreateNoWindow = $true
        $process.StartInfo.RedirectStandardOutput = $true
        $process.StartInfo.RedirectStandardError = $true
        $process.StartInfo.StandardOutputEncoding = [Text.Encoding]::UTF8
        $process.StartInfo.StandardErrorEncoding = [Text.Encoding]::UTF8
        $started = $process.Start()
        if (-not $started) { throw "$Name could not start." }
        $stdout = $process.StandardOutput.ReadToEndAsync()
        $stderr = $process.StandardError.ReadToEndAsync()
        if (-not $process.WaitForExit(10000)) { throw "$Name exceeded the 10-second limit." }
        if (-not [System.Threading.Tasks.Task]::WaitAll([System.Threading.Tasks.Task[]]@($stdout, $stderr), 1000)) {
            throw "$Name output did not close after process exit."
        }
        [pscustomobject]@{
            Code = $process.ExitCode
            Out = $stdout.Result.Replace("`r`n", "`n").TrimEnd([char[]]"`r`n")
            Err = $stderr.Result.Replace("`r`n", "`n").TrimEnd([char[]]"`r`n")
        }
    } finally {
        try {
            if ($started -and -not $process.HasExited) { $process.Kill(); [void]$process.WaitForExit(1000) }
        } finally {
            $process.Dispose()
            Remove-Item -LiteralPath $path -ErrorAction SilentlyContinue
        }
    }
}

function Assert-Output([string]$Name, [string]$Source, [string]$Expected) {
    $result = Invoke-Script $Name $Source
    if ($result.Code -ne 0 -or $result.Err -ne '' -or $result.Out -cne $Expected.Replace("`r`n", "`n")) {
        throw "$Name failed (exit $($result.Code)). Expected '$Expected'; received '$($result.Out)'; stderr '$($result.Err)'."
    }
    $script:passed++
}

function Assert-Error([string]$Name, [string]$Source, [switch]$Check) {
    $result = Invoke-Script $Name $Source -Check:$Check
    if ($result.Code -eq 0 -or $result.Err -notmatch 'Line [0-9]+:') {
        throw "$Name did not produce a nonzero exit and source diagnostic (exit $($result.Code), stderr '$($result.Err)')."
    }
    $script:passed++
}

Assert-Output 'Existing example' ([IO.File]::ReadAllText((Join-Path $PSScriptRoot '..\examples\hello.senda'))) "Hello world`nSenda is running`nSenda is running`nCondition matched"
Assert-Output 'Packaged condition example' ([IO.File]::ReadAllText((Join-Path $PSScriptRoot '..\examples\conditions.senda'))) "Condition matched`nRemaining: 3`nRemaining: 2`nRemaining: 1"
Assert-Output 'Packaged variable example' ([IO.File]::ReadAllText((Join-Path $PSScriptRoot '..\examples\variables.senda'))) "Ada`nname`nHello Ada!`nWelcome, Ada."
Assert-Output 'Sleep resumes a nested function' @'
call waitAndPrint
print "finished"
function waitAndPrint {
  print "before"
  sleep 20
  print "after"
}
'@ "before`nafter`nfinished"

Assert-Output 'Arithmetic precedence and variables' @'
let count 4
calc total (count + 1) * 2 - 3 / 2
print "${total}"
calc remainder 8 % 3
print "${remainder}"
calc signed -(-2) + +3
print "${signed}"
calc fraction 0.5 + 1.25
print "${fraction}"
'@ "8.5`n2`n5`n1.75"

Assert-Output 'Functions, forward calls, and local scope' @'
let shared "global"
call greet "Ada"
print "${shared}"
function greet name {
  print "${name}:${shared}"
  let shared "local"
  call nested
  print "${shared}"
  return
  print "unreachable"
}
function nested {
  print "${shared}"
}
'@ "Ada:global`nglobal`nlocal`nglobal"

Assert-Output 'While, continue, and break' @'
let i 0
let total 0
while ${i} < 6 {
  calc i i + 1
  if ${i} == 3 {
    continue
  }
  if ${i} >= 5 {
    break
  }
  calc total total + i
}
print "${i}:${total}"
'@ '5:7'

Assert-Output 'Else and comparison branches' @'
if "same" != "same" {
  print "wrong"
}
else {
  print "fallback"
}
if 2 <= 2 {
  print "equal"
}
else {
  print "wrong"
}
if 3 > 2 {
  print "greater"
}
'@ "fallback`nequal`ngreater"

Assert-Output 'Quoted braces and comments stay literal' @'
print "{"
print "}"
let brace "{"
print "${brace}"
print "#literal" # comment
'@ "{`n}`n{`n#literal"

Assert-Output 'Return unwinds nested loops' @'
call once
print "done"
function once {
  repeat 3 {
    print "once"
    return
  }
}
'@ "once`ndone"

Assert-Error 'Unknown function' 'call missing' -Check
Assert-Error 'Function argument count' @'
function greet name {
  print "${name}"
}
call greet
'@ -Check
Assert-Error 'Malformed arithmetic' 'calc result (2 + )' -Check
Assert-Output 'Unquoted trailing comment' "calc value 1+2# trailing comment`nprint `${value}" '3'
$checked = Invoke-Script 'Arithmetic syntax is separate from execution' 'calc result 1 / 0' -Check
if ($checked.Code -ne 0 -or $checked.Out -ne 'Syntax OK' -or $checked.Err -ne '') { throw 'Syntax checking evaluated arithmetic.' }
$script:passed++
Assert-Error 'Division by zero' 'calc result 1 / 0'
Assert-Error 'Modulo by zero' 'calc result 1 % 0'
Assert-Error 'Nonnumeric arithmetic variable' "let word `"text`"`ncalc result word + 1"
Assert-Error 'Unknown variable' 'print "${missing}"'
Assert-Error 'Break outside a loop' 'break' -Check
Assert-Error 'Continue outside a loop' 'continue' -Check
Assert-Error 'Return outside a function' 'return' -Check
Assert-Error 'Break cannot escape a function' @'
function stop {
  break
}
repeat 2 {
  call stop
}
'@ -Check
Assert-Error 'Function recursion is bounded' @'
function recurse {
  call recurse
}
call recurse
'@

Assert-Error 'Orphan else' "else {`n}" -Check
Assert-Error 'Duplicate parameter names ignore case' "function duplicate name Name {`n}" -Check
Assert-Error 'Duplicate function names ignore case' "function duplicate {`n}`nfunction Duplicate {`n}" -Check
Assert-Error 'Bare opening brace' '{' -Check
Assert-Error 'Arithmetic result must stay finite' 'calc result 1e308 * 1e308'

Assert-Output 'String equality and numeric ordering stay distinct' @'
if 02 == 2 {
  print "wrong"
}
else {
  print "different strings"
}
if 02 <= 2 {
  print "same numeric value"
}
if "Ada" != "ada" {
  print "case sensitive"
}
'@ "different strings`nsame numeric value`ncase sensitive"

Assert-Error 'Expression nesting is bounded' ('calc result ' + ('(' * 65) + '1' + (')' * 65)) -Check
Assert-Error 'Unary expression nesting is bounded' ('calc result ' + ('-' * 65) + '1') -Check

Assert-Error 'Integer rejects mixed signs' 'sleep +-0'
Assert-Output 'Arithmetic underflow stays finite' 'calc tiny 1e-999
print "${tiny}"' '0'
$unicode = [string][char]0xE9 + [char]0x3A9 + [char]::ConvertFromUtf32(0x1F600)
Assert-Output 'UTF-8 output and Unicode script path' ('print "' + $unicode + '"') $unicode
Assert-Error 'Numeric comparison rejects mixed signs in a value' "if `"+-1`" < 0 {`nprint wrong`n}"
Assert-Output 'Whitespace and leading plus in numbers' @'
sleep " +0 "
let value " +1.5 "
calc result value * 2
print "${result}"
'@ '3'

Assert-Output 'Captured return uses caller arguments before assignment' @'
let result "before"
call identity "${result}" -> result
print "${result}"
function identity value {
  return "${value}:after"
}
'@ 'before:after'

Assert-Output 'Nested return capture stays in caller local scope' @'
let result "global"
call outer "Ada" -> greeting
print "${greeting}:${result}"
function outer name {
  call inner "${name}" -> result
  return "${result}"
}
function inner name {
  return "Hello ${name}"
}
'@ 'Hello Ada:global'

Assert-Output 'Recursive results unwind through local scopes' @'
call factorial 5 -> answer
print "${answer}"
function factorial n {
  if ${n} <= 1 {
    return 1
  }
  calc previous n - 1
  call factorial "${previous}" -> subtotal
  calc result n * subtotal
  return "${result}"
}
'@ '120'

Assert-Output 'Return value exits nested loops' @'
call nested -> result
print "${result}"
function nested {
  repeat 3 {
    while 1 == 1 {
      return "finished"
    }
  }
  return "wrong"
}
'@ 'finished'

Assert-Output 'Empty returns and discarded values' @'
call bare -> first
call fallthrough -> second
call value
print "[${first}][${second}]"
function bare {
  return
}
function fallthrough {
  let local "invisible"
}
function value {
  return "discarded"
}
'@ '[][]'

Assert-Output 'Quoted arrow is a normal argument' @'
call identity "->" -> result
print "${result}"
function identity value {
  return "${value}"
}
'@ '->'

Assert-Error 'Function locals do not leak after capture' @'
call local -> result
print "${secret}"
function local {
  let secret "hidden"
  return "ok"
}
'@
Assert-Error 'Return values are not arithmetic expressions' "function value {`nreturn 1 + 2`n}" -Check
Assert-Error 'Capture requires a destination' "function value {`n}`ncall value ->" -Check
Assert-Error 'Capture requires a valid destination name' "function value {`n}`ncall value -> 123" -Check
Assert-Error 'Capture rejects trailing tokens' "function value {`n}`ncall value -> result extra" -Check
Assert-Error 'Return value outside function' 'return "wrong"' -Check
Assert-Error 'Include rejects an empty path' 'include ""' -Check
Assert-Error 'Include rejects substitution' 'include "${file}"' -Check
Assert-Error 'Include rejects NUL' ('include "bad' + [char]0 + 'path"') -Check

Assert-Output 'Parenthesized commands keep Senda values' @'
let name "Ada"
print("Hello")
print("a,b#c")
print(name)
print("${name}")
'@ "Hello`na,b#c`nAda`nAda"

$checked = Invoke-Script 'Hotkey chord aliases' @'
hotkey("^!q") {
  exit()
}
hotkey("`^#F12`") {
  exit
}
'@ -Check
if ($checked.Code -ne 0 -or $checked.Out -ne 'Syntax OK') { throw "Hotkey chord aliases failed: $($checked.Err)" }
$script:passed++

Assert-Error 'Duplicate shorthand modifier' "hotkey(`"^^q`") {`n  exit`n}" -Check
Assert-Error 'Missing closing parenthesis' 'print("hello"' -Check
Assert-Error 'Parenthesized command arity' 'print("one", "two")' -Check

Assert-Output 'Grouped quoted operands from published example' @'
let name "Ada"
if not (${name} == "" or ${name} == "guest") {
  print "named"
}
'@ 'named'
Assert-Output 'Conditions do not depend on whitespace token count' @'
if 1+2 == 3 {
  print "arithmetic"
}
if (1==1) {
  print "grouped"
}
if true and false {
  print "wrong"
}
else {
  print "boolean"
}
'@ "arithmetic`ngrouped`nboolean"
Assert-Output 'Quoted operators remain values in compound conditions' @'
if "==" == "==" and "and" == "and" and ")" == ")" {
  print "literal"
}
'@ 'literal'
Assert-Output 'Arithmetic and Boolean parentheses compose' @'
let count 3
if (${count}+1)*2 >= 8 and not (false or 2 > 3) {
  print "yes"
}
'@ 'yes'
Assert-Output 'Short circuit skips invalid runtime operands' @'
if true or ${missing} > 0 {
  print "skipRead"
}
if false and 1 / 0 > 0 {
  print "wrong"
}
else {
  print "skipDivision"
}
'@ "skipRead`nskipDivision"
Assert-Error 'Condition parentheses are bounded' ('if ' + ('(' * 65) + 'true' + (')' * 65) + " {`n}") -Check
Assert-Error 'Condition not operators are bounded' ('if ' + ('not ' * 65) + "true {`n}") -Check
Assert-Error 'Quoted condition command cannot bypass expression validation' "`"if`" 1 == 1 {`n}" -Check

Assert-Output 'Truth checks and comparison spelling' @'
if not false and not "" and not 0 and not "0.0" and not -0 {
  print "falseValues"
}
if "text" and true and 2 {
  print "trueValues"
}
if 2 != 2.0 and "2.0" == 2.0 {
  print "exactStrings"
}
'@ "falseValues`ntrueValues`nexactStrings"
Assert-Output 'Condition loop reevaluates function locals' @'
call count
function count {
  let i 0
  while (${i}+1) <= 3 and not false {
    calc i i + 1
    print "${i}"
  }
}
'@ "1`n2`n3"
Assert-Output 'Numeric grammar and variable arithmetic' @'
let n 3
if n * 2 == 6 and ${n}*2==6 and 1e+2 == 100.0 {
  print "wrongEquality"
}
if -(-2)+3*4 == 14 and 1e+2 >= 100 and 8%3==2 {
  print "math"
}
if "file-name" == "file-name" and "C:/path" == "C:/path" and "1example" == "1example" {
  print "legacyWords"
}
'@ "math`nlegacyWords"
Assert-Output 'Substituted values are data, not syntax' @'
let data "x\" or true # not source"
if ${data} == "x\" or true # not source" and "#" == "#" { # comment
  print "safe"
}
'@ 'safe'
foreach ($bad in @('true and', 'not', '1 < 2 < 3', '1 = 1', '()', '"a" "b"', 'true or (1 + )', 'true or (false')) {
  Assert-Error "Malformed condition: $bad" ("if $bad {`n}") -Check
}
foreach ($bad in @('1 / 0 > 0', '1e308 * 1e308 > 0', '1e999', '${missing} + 1 > 0', '"word" + 1 > 0')) {
  Assert-Error "Invalid evaluated condition: $bad" ("if $bad {`n}")
}
$syntaxOnly = Invoke-Script 'Condition check does not evaluate' "if `${unknown} + 1 / 0 > 0 {`n}" -Check
if ($syntaxOnly.Code -ne 0 -or $syntaxOnly.Out -ne 'Syntax OK') { throw 'Condition check evaluated a runtime operand.' }
$script:passed++
foreach ($bad in @('print("x",)', 'print(,"x")', 'sleep() 100', 'move(1 2)', 'print("x" # comment)', 'exit() extra')) {
  Assert-Error "Malformed command call: $bad" $bad -Check
}

Assert-Output 'Window queries use string results and function scope' @'
let found "untouched"
call query -> result
print "${found}:${result}"
function query {
  winfind(found, "id:0")
  winactive(active, "id:0")
  winwaitclose("id:0", 0)
  return "${found}:${active}"
}
'@ 'untouched:0:false'
foreach ($selector in @('plain title', 'title:', 'unknown:x', 'id:-1', 'id:1.5', 'id:18446744073709551616', 'exe:C:/app.exe')) {
    Assert-Error "Invalid window selector: $selector" ('winfind found "' + $selector + '"') -Check
}
Assert-Error 'Invalid window query destination' 'winfind ${found} "id:0"' -Check
Assert-Error 'Window wait requires timeout' 'winwait "id:0"' -Check
Assert-Error 'Dynamic window selector validation' "let selector `"bad`"`nwinfind found `${selector}"
Assert-Error 'Window wait timeout' 'winwait("id:0", 0)'
Assert-Error 'Window active wait timeout' 'winwaitactive("id:0", 0)'
Assert-Error 'Missing activation target' 'winactivate("id:0", 0)'
foreach ($timeout in @('-1','3600001','1.5','text')) {
    Assert-Error "Invalid window timeout: $timeout" ("winwaitclose id:0 $timeout")
}
$syntaxOnly = Invoke-Script 'Window check does not query desktop' 'winactivate("id:0", 0)' -Check
if ($syntaxOnly.Code -ne 0 -or $syntaxOnly.Out -ne 'Syntax OK') { throw 'Window check accessed the desktop.' }
$script:passed++
$windowExample = Invoke-Script 'Window hotkey example syntax' ([IO.File]::ReadAllText((Join-Path $PSScriptRoot '..\examples\window-hotkey.senda'))) -Check
if ($windowExample.Code -ne 0 -or $windowExample.Out -ne 'Syntax OK') { throw 'Window hotkey example failed syntax checking.' }
$script:passed++
Assert-Output 'Bare variables and quoted literals' @'
let name "Ada"
let copy name
print(name)
print("name")
print(copy)
print("{name}")
print(f"Hello {name}!")
if name == "Ada" and copy == name {
  print("Matched")
}
'@ "Ada`nname`nAda`n{name}`nHello Ada!`nMatched"
Assert-Output 'Bare values across functions and loops' @'
let total 99
let count 3
call sum count -> total
print(total)
function sum count {
  let total 0
  repeat count {
    calc total total+1
  }
  while total<5 {
    calc total total+1
  }
  if total-1==4 and not total==0 {
    return total
  }
  return "wrong"
}
'@ '5'
Assert-Output 'Case insensitive variables, local shadowing and call capture' @'
let NAME "global"
call identity NAME -> NAME
print(name)
function identity name {
  let copy NAME
  let name "local"
  print(f"{copy}:{name}")
  return copy
}
'@ "global:local`nglobal"
Assert-Output 'Formatting escapes, punctuation and data isolation' @'
let name "Ada"
let data "{missing}"
print(f"{{name}}={name}, # {data}")
print(f"{{{name}}}")
if f"x{name}" == "xAda" and "clipboard" == "clipboard" {
  print("literal")
}
if true or unknown > 0 {
  print("skipped")
}
if false and f"{unknown}" == "x" {
  print("wrong")
}
'@ "{name}=Ada, # {missing}`n{Ada}`nliteral`nskipped"
Assert-Output 'Dynamic window selectors and numeric command arguments' @'
let id 0
let timeout 0
let selector f"id:{id}"
winfind(found, selector)
winactive(active, f"id:{found}")
winwaitclose(selector, timeout)
sleep(timeout)
print(f"{found}:{active}")
'@ '0:false'
Assert-Output 'Legacy substitution remains available' @'
let name "Ada"
print ${name}
print "Hello ${name}"
if ${name} == "Ada" {
  print("legacy")
}
'@ "Ada`nHello Ada`nlegacy"
foreach ($source in @('print(missing)', 'let name Ada', 'let copy missing', 'sleep(missing)', 'winfind found missing', 'if missing == "x" {', 'if missing {')) {
    if ($source.EndsWith('{')) { $source += "`n}" }
    Assert-Error "Undefined bare variable: $source" $source
}
foreach ($text in @('{', '}', '{}', '{1}', '{name+1}', '{name', '{name}}')) {
    Assert-Error "Invalid format: $text" ('print(f"'+$text+'")') -Check
}
Assert-Error 'Skipped conditions still validate format strings' "if true or f`"{}`" {`n}" -Check
Assert-Error 'Unknown format variable' 'print(f"{missing}")'
Assert-Error 'Arithmetic rejects formatted strings' 'calc result f"{name}"' -Check
foreach ($word in @('true','false','and','or','not','clipboard')) {
    Assert-Error "Reserved variable: $word" ("let $word 1") -Check
}
foreach ($source in @('include f"{path}"', 'hotkey(f"{chord}") {', 'let "name" 1', 'winfind "found" "id:0"', 'function f "name" {')) {
    if ($source.EndsWith('{')) { $source += "`n}" }
    Assert-Error "Literal declaration validation: $source" $source -Check
}
Assert-Error 'Dynamic invalid key fails before sending input' "let chord `"NotAKey`"`nkey(chord)"
$checked = Invoke-Script 'Variable check does not evaluate names or formats' @'
print(unknown)
print(f"{unknown}")
winfind(found, selector)
winactivate(selector, timeout)
key(chord)
'@ -Check
if ($checked.Code -ne 0 -or $checked.Out -ne 'Syntax OK') { throw 'Syntax checking evaluated variable names.' }
$script:passed++
$checked = Invoke-Script 'Mouse commands and variable arguments syntax' @'
click()
click("right")
click(button)
mousedown("LButton")
mouseup(button)
scroll(ticks)
scrollx(-2)
moverel(dx, dy)
mousepos(x, y)
drag(x, y, duration)
drag(100, 200, 300, "x2")
'@ -Check
if ($checked.Code -ne 0 -or $checked.Out -ne 'Syntax OK') { throw 'Mouse syntax check failed.' }
$script:passed++
Assert-Output 'Zero scrolling performs no input' "let ticks 0`nscroll(ticks)`nscrollx(ticks)`nprint(`"done`")" 'done'
foreach ($source in @('click("wheel")', 'click("left", 2)', 'mousedown()', 'mouseup("bad")', 'scroll()', 'scrollx(1, 2)', 'moverel(1)', 'mousepos(x, X)', 'mousepos("x", y)', 'mousepos(x, false)', 'drag(1, 2)', 'drag(1, 2, 0, "invalid")', 'drag(1, 2, 0, "left", 9)')) {
    Assert-Error "Invalid mouse syntax: $source" $source -Check
}
foreach ($source in @('scroll(10001)', 'scrollx(-10001)', 'scroll(1.5)', 'moverel(32768, 0)', 'moverel(0, -32769)', 'drag(1, 2, -1)', 'drag(1, 2, 60001)', 'drag(40000, 2, 10)', 'drag(1, 40000, 10)')) {
    Assert-Error "Mouse bounds fail before input: $source" $source
}
foreach ($command in @('click', 'mousedown', 'mouseup')) {
    Assert-Error "Dynamic invalid mouse button: $command" ("let button `"invalid`"`n$command(button)")
}
Assert-Error 'Dynamic drag button validated before moving' "let button `"invalid`"`ndrag(1, 2, 10, button)"
$checked = Invoke-Script 'State and clipboard command syntax' @'
keystate(pressed, "F6")
mousestate(pressed, "XButton1")
keywait(key, state, timeout)
mousewait(button, state, timeout)
clipread(text)
clipwait(timeout)
'@ -Check
if ($checked.Code -ne 0 -or $checked.Out -ne 'Syntax OK') { throw 'State command syntax failed.' }
$script:passed++
foreach ($source in @('keystate("pressed", "F6")','keystate(pressed,"noKey")','mousestate(pressed,"noButton")','keywait("F6","invalid",0)','mousewait("left","invalid",0)','clipread("text")','clipread(false)','clipwait()','keywait("F6","up")','mousewait("wheel","up",0)')) {
    Assert-Error "State command validation: $source" $source -Check
}
foreach ($source in @('clipwait(-1)', 'clipwait(3600001)', 'keywait("F6","up",-1)', 'mousewait("left","down",1.5)')) {
    Assert-Error "State timeout validation: $source" $source
}
$emoji = [char]::ConvertFromUtf32(0x1F600)
$accent = [string][char]0xE9
$accentUpper = [string][char]0xC9
$combining = [string][char]0x301
Assert-Output 'Unicode code point positions' (@'
let text "A<emoji><accent>"
strlen(size, text)
print(size)
substr(part, text, 2, 1)
print(part)
substr(part, text, -1)
print(part)
substr(part, text, -99, 1)
print(part)
substr(part, text, 99)
print(f"[{part}]")
strfind(position, text, "<emoji>")
print(position)
strfind(position, text, "<accent>", 2)
print(position)
strfind(position, text, "<emoji>", 3)
print(position)
strlen(size, "e<combining>")
print(size)
'@.Replace('<emoji>',$emoji).Replace('<accent>',$accent).Replace('<combining>',$combining)) "3`n$emoji`n$accent`nA`n[]`n2`n3`n0`n2"
Assert-Output 'Empty text and boundary positions' @'
strlen(n, "")
print(n)
substr(s, "", 1)
print(f"[{s}]")
substr(s, "abc", 1, 0)
print(f"[{s}]")
substr(s, "abc", 2, 2147483647)
print(s)
strfind(n, "abc", "a", 2147483647)
print(n)
strfind(n, "", "x")
print(n)
strlower(s, "")
strupper(s, s)
trim(s, s)
print(f"[{s}]")
'@ "0`n[]`n[]`nbc`n0`n0`n[]"
Assert-Output 'Replacement is exact, nonoverlapping, and does not rescan' @'
strreplace(result, "aaaa", "aa", "b")
print(result)
strreplace(result, "a", "a", "aa")
print(result)
strreplace(result, "aAa", "a", "")
print(result)
strreplace(result, "abc", "z", "x")
print(result)
strfind(found, "ABC", "a")
print(found)
strreplace(result, "", "x", "z")
print(f"[{result}]")
'@ "bb`naa`nA`nabc`n0`n[]"
Assert-Output 'Unicode replacement and invariant case conversion' (@'
strreplace(result, "<emoji><accent><emoji>", "<emoji>", "ok")
print(result)
strupper(result, "<accent>a")
print(result)
strlower(result, result)
print(result)
'@.Replace('<emoji>',$emoji).Replace('<accent>',$accent)) "ok${accent}ok`n${accentUpper}A`n${accent}a"
Assert-Output 'Trim preserves internal whitespace' @'
trim(result, " \t first  second\n \t")
print(result)
trim(result, " \t\n")
print(f"[{result}]")
'@ "first  second`n[]"
Assert-Output 'Text arguments, local scope, destination reuse, and formatted text' @'
let result "outer"
let start 2
call extract "test" start -> captured
print(captured)
print(result)
strlen(result, f"{captured}!")
print(result)
function extract text start {
  substr result text start
  strupper(result, result)
  return result
}
'@ "EST`nouter`n4"
foreach ($source in @('strlen("n","abc")','strlen(true,"abc")','strlen(n)','strlen(n,"abc",1)','substr(s,"abc")','substr(s,"abc",1,2,3)','strfind(p,"abc")','strreplace(s,"abc","a")','trim(s,"x","y")','strupper(s)','strlower(s,"a",3)')) {
    Assert-Error "Text syntax validation: $source" $source -Check
}
foreach ($source in @('substr(s,"abc",0)','substr(s,"abc",1,-1)','substr(s,"abc",1.5)','substr(s,"abc",2147483648)','substr(s,"abc",1,1.0)','strfind(p,"abc","a",0)','strfind(p,"abc","a",-1)','strfind(p,"abc","")','strreplace(s,"abc","","x")','strlen(n,missing)')) {
    Assert-Error "Text runtime validation: $source" $source
}
Assert-Output 'Math functions in arithmetic and conditions' @'
let x -2.5
calc value abs(x)+ceil(x)+floor(x)+trunc(x)
print(value)
calc value sqrt(pow(3,2)+pow(4,2))
print(value)
calc value max(1,min(9,3,7),-2)
print(value)
calc value round(1.25,1)
print(value)
calc value round(-1.25,1)
print(value)
calc value round(125,-1)
print(value)
calc value round(-125,-1)
print(value)
calc value ROUND(-2.5)
print(value)
calc value floor(-2.1)
print(value)
calc value trunc(-2.9)
print(value)
if sqrt(pow(3,2)+pow(4,2)) == 5 and round(1.25,1) == 1.3 and abs(-5) == 5 {
  print("matched")
}
let abs 7
calc value abs+abs(-2)
print(value)
'@ "-4.5`n5`n3`n1.3`n-1.3`n130`n-130`n-3`n-3`n-2`nmatched`n9"
Assert-Output 'Transcendental functions and numeric extremes' @'
calc value sin(0)+cos(0)+tan(0)+asin(0)+acos(1)+atan(0)+log(1)+log10(100)+exp(0)
print(value)
calc value round(1e308,15)
if value >= 1e308 and value <= 1e308 {
  print("large finite round")
}
calc value exp(-10000)
print(value)
calc value round(-0.1)
print(value)
if abs(sin(asin(0.5))-0.5) < 0.000001 and abs(exp(log(10))-10) < 0.000001 {
  print("identities")
}
'@ "4`nlarge finite round`n0`n0`nidentities"
Assert-Output 'Math functions respect short circuit evaluation' @'
if true or sqrt(-1) > 0 {
  print("or skipped")
}
if false and pow(missing,2) > 0 {
  print("unreachable")
}
if true or round(1,99) > 0 {
  print("arguments skipped")
}
'@ "or skipped`narguments skipped"
Assert-Output 'Math in local functions and while loops' @'
call magnitude -3 4 -> result
print(result)
let n 3
while abs(n) > 1 {
  calc n n-1
}
print(n)
function magnitude x y {
  calc answer sqrt(pow(x,2)+pow(y,2))
  return answer
}
'@ "5`n1"
foreach ($expression in @('sqrt(-1)','log(0)','log(-1)','log10(0)','acos(2)','asin(-2)','pow(-2,0.5)','pow(0,-1)','exp(10000)','pow(1e308,2)','round(1,1.5)','round(1,16)','round(1,-16)','sqrt(missing)')) {
    Assert-Error "Math runtime validation: $expression" "calc value $expression"
    Assert-Error "Condition math runtime validation: $expression" "if $expression > 0 {`nprint(`"unreachable`")`n}"
    $checked = Invoke-Script "Math syntax only: $expression" "calc value $expression" -Check
    if ($checked.Code -ne 0) { throw "Syntax check evaluated $expression" }
    $script:passed++
}
foreach ($expression in @('sqrt()','pow(2)','abs(1,2)','max(1)','round()','round(1,2,3)','unknown(1)','max(1,)','max(,1)','sqrt(1','sqrt(1))','max(1 2)','sqrt(,)',('max('+ ((1..65) -join ',') + ')'))) {
    Assert-Error "Invalid math syntax: $expression" "calc value $expression" -Check
    Assert-Error "Invalid skipped math syntax: $expression" "if true or $expression > 0 {`nprint(`"unreachable`")`n}" -Check
}
$nested = ('abs(' * 70) + '1' + (')' * 70)
Assert-Error 'Math call nesting is bounded' "calc value $nested" -Check
Assert-Error 'Condition math call nesting is bounded' "if $nested > 0 {`nprint(`"unreachable`")`n}" -Check
$many = 'max(' + ((1..64) -join ',') + ')'
Assert-Output '64 argument math call' "calc value $many`nprint(value)" '64'
Assert-Output 'Runtime queries and environment reads use function locals' @'
envset("SENDA_LANGUAGE_TEST_VALUE", "fixture")
let value "outer"
call probe
print(value)
envdelete("SENDA_LANGUAGE_TEST_VALUE")
function probe {
  argcount(value)
  print(value)
  envget(value, "SENDA_LANGUAGE_TEST_VALUE")
  print(value)
  scriptdir(value)
  strlen(size,value)
  if size <= 0 {
    print(missing)
  }
}
'@ "0`nfixture`nouter"
foreach ($source in @('argcount("n")','arg("value",1)','arg(value)','scriptpath(true)','scriptdir("path")','workdir()','setworkdir()','envget("value","x")','envexists(false,"x")','envset("x")','envdelete()')) {
    Assert-Error "Runtime context syntax: $source" $source -Check
}
foreach ($source in @('envget(value,"")','envexists(found,"a=b")','envset("a=b","x")','envdelete("")','setworkdir(missing)')) {
    Assert-Error "Runtime context validation: $source" $source
}
Assert-Output 'Catch receives diagnostic and failed assignment preserves destination' @'
let result "unchanged"
try {
  calc result sqrt(-1)
  print("unreachable")
}
catch problem {
  strfind(at, problem, "Line 3:")
  if at <= 0 {
    print(missing)
  }
  strfind(at, problem, "sqrt")
  if at <= 0 {
    print(missing)
  }
  print("caught")
}
finally {
  print(result)
}
print("continued")
'@ "caught`nunchanged`ncontinued"
Assert-Output 'Successful try skips catch and preserves catch destination' @'
let problem "existing"
try {
  print("body")
}
catch problem {
  print("unreachable")
}
finally {
  print("cleanup")
}
print(problem)
try {
  print("no catch")
}
finally {
}
'@ "body`ncleanup`nexisting`nno catch"
Assert-Output 'Nested errors propagate after inner cleanup' @'
try {
  try {
    throw("first")
  }
  finally {
    print("inner cleanup")
  }
}
catch problem {
  strfind(at,problem,"first")
  if at <= 0 {
    print(missing)
  }
  print("outer caught")
}
finally {
  print("outer cleanup")
}
'@ "inner cleanup`nouter caught`nouter cleanup"
Assert-Output 'Error in catch propagates after finally' @'
try {
  try {
    throw "first"
  }
  catch problem {
    throw "second"
  }
  finally {
    print("cleanup")
  }
}
catch problem {
  strfind(at,problem,"second")
  if at <= 0 {
    print(missing)
  }
  print("caught second")
}
'@ "cleanup`ncaught second"
Assert-Output 'Cleanup error supersedes pending error' @'
try {
  try {
    throw "first"
  }
  finally {
    throw "cleanup failed"
  }
}
catch problem {
  strfind(at,problem,"cleanup failed")
  if at <= 0 {
    print(missing)
  }
  print("caught cleanup")
}
'@ 'caught cleanup'
Assert-Output 'Finally runs before return while preserving evaluated result' @'
call compute -> result
print(result)
function compute {
  let value "original"
  try {
    return value
  }
  finally {
    let value "changed"
    print(value)
  }
}
'@ "changed`noriginal"
Assert-Output 'Finally runs on loop transfers and permits local loop transfers' @'
repeat 2 {
  try {
    continue
  }
  finally {
    repeat 2 {
      break
    }
    print("continue cleanup")
  }
  print("unreachable")
}
repeat 2 {
  try {
    break
  }
  finally {
    print("break cleanup")
  }
}
'@ "continue cleanup`ncontinue cleanup`nbreak cleanup"
Assert-Output 'Catch destination uses current function scope after callee failure' @'
let problem "outer"
call recover
print(problem)
function recover {
  try {
    call fail
  }
  catch problem {
    strfind(at,problem,"callee failure")
    if at <= 0 {
      print(missing)
    }
    print("recovered")
  }
}
function fail {
  let problem "callee"
  throw f"calculated {problem} failure"
}
'@ "recovered`nouter"
foreach ($body in @("exit()", "throw(`"oops`")")) {
    Assert-Output 'Exit cannot be trapped or delayed by finally' ("try {`nprint(`"before`")`n$body`n}`ncatch problem {`nexit()`n}`nfinally {`nprint(`"unreachable`")`n}`nprint(`"unreachable`")") 'before'
}
Assert-Error 'Uncaught explicit throw' 'throw("oops")'
Assert-Error 'Try finally does not swallow errors' "try {`nthrow(`"oops`")`n}`nfinally {`n}"
foreach ($source in @("try {`n}","catch problem {`n}","finally {`n}","try {`n}`ncatch {`n}","try {`n}`ncatch `"problem`" {`n}","try {`n}`ncatch false {`n}","try {`n}`nfinally extra {`n}","try {`n}`nfinally {`n}`ncatch problem {`n}","try {`n}`ncatch a {`n}`ncatch b {`n}","try {`n}`nfinally {`n}`nfinally {`n}","try {`n}`nprint(`"gap`")`ncatch a {`n}","try {`n}`ncatch a {`ncall missing`n}","try {`n}`nfinally {`ncall missing`n}","function f {`ntry {`n}`nfinally {`nreturn 1`n}`n}","repeat 1 {`ntry {`n}`nfinally {`nbreak`n}`n}","repeat 1 {`ntry {`n}`nfinally {`ncontinue`n}`n}",'throw()','throw("a","b")')) {
    Assert-Error "Structured error syntax: $source" $source -Check
}
Assert-Output 'One-shot timer keeps script alive and runs in local scope' @'
let value "global"
settimer("finish", -1)
print("top")
function finish {
  print(value)
  let value "local"
  call inspect
  print(value)
  return "ignored"
}
function inspect {
  print(value)
}
'@ "top`nglobal`nglobal`nlocal"
Assert-Output 'Busy script defers timer and missed intervals coalesce' @'
settimer("tick", 1)
sleep(60)
print("top finished")
function tick {
  print("one callback")
  settimer("tick", 0)
}
'@ "top finished`none callback"
Assert-Output 'Timer can cancel and reschedule itself as a one-shot' @'
settimer("tick", 1)
function tick {
  print("tick")
  settimer("tick", 0)
  settimer("tick", -60000)
  settimer("stop", -50)
}
function stop {
  settimer("tick", 0)
  print("stopped")
}
'@ "tick`nstopped"
Assert-Output 'Dynamic timer name, cancellation before dispatch, and case-insensitive replacement' @'
let name "finish"
settimer(name,-1)
settimer("FINISH",0)
settimer(f"{name}",-1)
print("top")
function finish {
  print("finish")
}
'@ "top`nfinish"
Assert-Output 'Callbacks do not nest while another callback sleeps' @'
settimer("first",-1)
settimer("second",-20)
function first {
  print("first start")
  sleep(80)
  print("first end")
}
function second {
  print("second")
}
'@ "first start`nfirst end`nsecond"
Assert-Output 'Timer callback can handle failures and run cleanup' @'
settimer("tick",-1)
function tick {
  try {
    throw "fixture"
  }
  catch problem {
    print("caught")
  }
  finally {
    print("cleanup")
  }
}
'@ "caught`ncleanup"
Assert-Output 'Timer cancellation allows automatic script completion' @'
settimer("tick",3600000)
settimer("tick",0)
settimer("tick",0)
print("done")
function tick {
  print("unreachable")
}
'@ 'done'
Assert-Output 'Exit from a callback stops outstanding timers' @'
settimer("stop",-1)
settimer("later",3600000)
function stop {
  print("exiting")
  exit()
}
function later {
  print("unreachable")
}
'@ 'exiting'
Assert-Error 'Uncaught timer error terminates script' "settimer(`"fail`",-1)`nfunction fail {`nthrow(`"fixture failure`")`n}"
foreach ($source in @('settimer()','settimer("missing",1)',"settimer(`"needsArg`",1)`nfunction needsArg value {`n}","settimer(`"tick`",1,2)`nfunction tick {`n}")) {
    Assert-Error "Timer syntax validation: $source" $source -Check
}
foreach ($period in @('1.5','3600001','-3600001')) {
    Assert-Error "Timer period validation: $period" "settimer(`"tick`",$period)`nfunction tick {`n}"
}
Assert-Output 'Dynamic invalid callback is catchable' @'
let name "missing"
try {
  settimer(name, 1)
}
catch problem {
  print("caught")
}
'@ 'caught'
$timerLimit = New-Object Collections.Generic.List[string]
for ($i = 1; $i -le 257; $i++) {
    $timerLimit.Add("settimer(`"tick$i`",3600000)")
    $timerLimit.Add("function tick$i {`n}")
}
Assert-Error 'Active timer limit is enforced' ($timerLimit -join "`n")
$reuseTimers = New-Object Collections.Generic.List[string]
for ($i = 1; $i -le 256; $i++) {
    $reuseTimers.Add("settimer(`"tick$i`",3600000)")
    $reuseTimers.Add("function tick$i {`n}")
}
$reuseTimers.Add("settimer(`"tick1`",0)`nsettimer(`"replacement`",3600000)`nprint(`"reused`")`nexit()`nfunction replacement {`n}")
Assert-Output 'All 256 timer slots and reuse after cancellation' ($reuseTimers -join "`n") 'reused'
Assert-Output 'Invalid timer update preserves existing schedule' @'
settimer("tick",-1)
try {
  settimer("tick",1.5)
}
catch problem {
  print("caught")
}
function tick {
  print("still scheduled")
}
'@ "caught`nstill scheduled"
$repeated = Invoke-Script 'Repeating timer fires more than once' @'
settimer("tick", 1)
settimer("stop", -1000)
function tick {
  print("tick")
}
function stop {
  settimer("tick",0)
  print("stopped")
}
'@
if ($repeated.Code -ne 0 -or $repeated.Err -ne '' -or $repeated.Out -notmatch '^(tick\n){2,}stopped$') { throw "Repeating timer failed: $($repeated.Out) $($repeated.Err)" }
$script:passed++
Write-Output "Senda language checks passed ($script:passed cases)."
