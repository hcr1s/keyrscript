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
Assert-Error 'Nonnumeric arithmetic variable' "let word text`ncalc result word + 1"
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
Assert-Error 'Numeric comparison rejects mixed signs' "if +-1 < 0 {`nprint wrong`n}"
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

Assert-Output 'Lua-style calls, assignments, functions, and blocks' @'
-- Luau-style comment
local name = "Ada"
local count = 1
count = count + 1
if count >= 2 then
  print("Hello ${name}")
else
  print("wrong")
end
function twice(value)
  local result = value * 2
  return result
end
local answer = twice(count)
print(answer)
print(name) -- trailing comment
'@ "Hello Ada`n4`nAda"

Assert-Output 'Lua-style while and repeat mix with braces' @'
local count = 0
while count < 2 do
  count = count + 1
end
repeat(2) do
  if count == 2 then
    print("ok")
  end
end
'@ "ok`nok"

$checked = Invoke-Script 'AHK modifier hotkeys and Lua-style hotkey' @'
^!g::{
  Send("Hello")
}
#q::exit
^#F12::exit
hotkey("^!F11") do
  exit
end
'@ -Check
if ($checked.Code -ne 0 -or $checked.Out -ne 'Syntax OK') { throw "AHK/Lua hotkeys failed: $($checked.Err)" }
$script:passed++

Assert-Error 'Lua block requires end' "if 1 == 1 then`n  print('x')`n}" -Check
Assert-Error 'Parenthesized call arity' 'print("one", "two")' -Check
Assert-Error 'Unsupported arithmetic in call is rejected' 'print(2+2)' -Check
Assert-Error 'Nested AHK hotkeys are rejected' 'g::g::exit' -Check
$colonHotkey = Invoke-Script 'AHK inline action can contain quoted colons' 'g::print("a::b")' -Check
if ($colonHotkey.Code -ne 0 -or $colonHotkey.Out -ne 'Syntax OK') { throw "Quoted AHK colons failed: $($colonHotkey.Err)" }
$script:passed++
Assert-Error 'Unknown captured function' 'local result = missing("Ada")' -Check
$inlineError = Invoke-Script 'AHK inline action has source line' "print(`"before`")`n^!g::unknown()" -Check
if ($inlineError.Code -eq 0 -or $inlineError.Err -notmatch 'Line 2:') { throw "AHK inline diagnostic used the wrong line: $($inlineError.Err)" }
$script:passed++
Assert-Output 'Luau and AHK comments' "-- comment`n; comment`nprint(`"a--b`")-- trailing`nprint(`"c;d`") ; trailing" "a--b`nc;d"

Write-Output "Senda language checks passed ($script:passed cases)."
