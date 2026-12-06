$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$exe = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\tests\build\senda.exe'))
$temporary = [IO.Path]::GetFullPath([IO.Path]::GetTempPath()).TrimEnd('\')
$root = Join-Path $temporary ('senda-runtime-' + [guid]::NewGuid().ToString('N'))
[void][IO.Directory]::CreateDirectory($root)
$scriptPath = Join-Path $root 'entry with spaces.senda'
$script:passed = 0
function Write-Script([string]$Source) { [IO.File]::WriteAllText($scriptPath, $Source, (New-Object Text.UTF8Encoding($false))) }
function Quote-Argument([string]$Value) {
    $result = New-Object Text.StringBuilder
    [void]$result.Append('"')
    $slashes = 0
    foreach ($character in $Value.ToCharArray()) {
        if ($character -eq '\') { $slashes++; continue }
        if ($character -eq '"') {
            [void]$result.Append(('\' * (2 * $slashes + 1)))
        } else { [void]$result.Append(('\' * $slashes)) }
        [void]$result.Append($character)
        $slashes = 0
    }
    [void]$result.Append(('\' * (2 * $slashes))).Append('"')
    $result.ToString()
}
function Invoke-Runtime([string[]]$Arguments, [string]$WorkingDirectory = $root) {
    $process = New-Object Diagnostics.Process
    $started = $false
    try {
        $process.StartInfo.FileName = $exe
        $process.StartInfo.Arguments = ($Arguments | ForEach-Object { Quote-Argument $_ }) -join ' '
        $process.StartInfo.WorkingDirectory = $WorkingDirectory
        $process.StartInfo.UseShellExecute = $false
        $process.StartInfo.CreateNoWindow = $true
        $process.StartInfo.RedirectStandardOutput = $true
        $process.StartInfo.RedirectStandardError = $true
        $process.StartInfo.StandardOutputEncoding = [Text.Encoding]::UTF8
        $process.StartInfo.StandardErrorEncoding = [Text.Encoding]::UTF8
        $process.StartInfo.EnvironmentVariables['SENDA_RUNTIME_INHERITED'] = 'fixture parent value'
        $started = $process.Start()
        $stdout = $process.StandardOutput.ReadToEndAsync()
        $stderr = $process.StandardError.ReadToEndAsync()
        if (-not $process.WaitForExit(10000)) { throw 'Runtime fixture exceeded its time limit.' }
        if (-not [Threading.Tasks.Task]::WaitAll([Threading.Tasks.Task[]]@($stdout,$stderr),1000)) { throw 'Output did not close.' }
        [pscustomobject]@{ Code=$process.ExitCode; Out=$stdout.Result.Replace("`r`n","`n").TrimEnd([char[]]"`n"); Err=$stderr.Result }
    } finally {
        if ($started -and -not $process.HasExited) { $process.Kill(); [void]$process.WaitForExit(1000) }
        $process.Dispose()
    }
}
function Assert-Result($Result, [string]$Expected) {
    if ($Result.Code -ne 0 -or $Result.Err -ne '' -or $Result.Out -cne $Expected) { throw "Runtime case failed: expected '$Expected'; got '$($Result.Out)', exit $($Result.Code), $($Result.Err)" }
    $script:passed++
}
function Assert-Failure($Result) {
    if ($Result.Code -eq 0 -or $Result.Err -eq '') { throw 'Expected a runtime/usage error.' }
    $script:passed++
}
try {
    Write-Script @'
argcount(count)
print(count)
let index 1
while index <= count {
  arg(value, index)
  print(f"[{value}]")
  calc index index+1
}
'@
    $values = @('two words', '', 'a"b', 'C:\path\', 'x\"y', '--check', '--', '$name', '{name}', ([char]::ConvertFromUtf32(0x1F600)))
    $expected = "$($values.Count)`n" + (($values | ForEach-Object { '[' + $_ + ']' }) -join "`n")
    Assert-Result (Invoke-Runtime (@($scriptPath) + $values)) $expected
    Assert-Result (Invoke-Runtime @($scriptPath)) '0'
    Assert-Result (Invoke-Runtime @('--', $scriptPath, 'item')) "1`n[item]"
    Assert-Result (Invoke-Runtime @('--check', $scriptPath)) 'Syntax OK'
    Assert-Failure (Invoke-Runtime @('--check', $scriptPath, 'extra'))
    Assert-Failure (Invoke-Runtime @('--check'))
    Assert-Failure (Invoke-Runtime @('--'))
    Assert-Failure (Invoke-Runtime @('--invalid'))
    Assert-Failure (Invoke-Runtime @())
    $helper = Join-Path $root 'helper.senda'
    [IO.File]::WriteAllText($helper, "function inspect {`nscriptpath(path)`nscriptdir(folder)`nprint(path)`nprint(folder)`narg(item,1)`nreturn item`n}")
    $child = Join-Path $root 'child'
    [void][IO.Directory]::CreateDirectory($child)
    Write-Script @'
include "helper.senda"
workdir(before)
arg(target, 1)
setworkdir(target)
workdir(after)
call inspect -> value
print(before)
print(after)
print(value)
'@
    Assert-Result (Invoke-Runtime @('entry with spaces.senda', $child)) "$scriptPath`n$root`n$root`n$child`n$child"
    foreach ($source in @('arg(value,0)','arg(value,1)','arg(value,1.5)','arg(value,-1)','setworkdir("")','setworkdir("missing-folder")')) {
        Write-Script $source
        Assert-Failure (Invoke-Runtime @($scriptPath))
    }
    $name = 'SENDA_RUNTIME_' + [guid]::NewGuid().ToString('N')
    Write-Script @'
arg(name,1)
envset(name,"known test text")
envget(value,name)
print(value)
envexists(found,name)
print(found)
envset(name,"")
envexists(found,name)
print(found)
envget(value,name)
print(f"[{value}]")
envdelete(name)
envdelete(name)
envexists(found,name)
print(found)
envget(value,name)
print(f"[{value}]")
'@
    Assert-Result (Invoke-Runtime @($scriptPath,$name)) "known test text`ntrue`ntrue`n[]`nfalse`n[]"
    if ([Environment]::GetEnvironmentVariable($name,'Process') -ne $null) { throw 'Child changed parent environment.' }
    Write-Script "envget(value,`"SENDA_RUNTIME_INHERITED`")`nprint(value)"
    Assert-Result (Invoke-Runtime @($scriptPath)) 'fixture parent value'
    Write-Output "Senda runtime context checks passed ($script:passed cases). Only fixture arguments, paths, and an isolated environment name were used."
} finally {
    if ([IO.Path]::GetDirectoryName([IO.Path]::GetFullPath($root)) -cne $temporary -or [IO.Path]::GetFileName($root) -notmatch '^senda-runtime-[0-9a-f]{32}$') { throw 'Refusing cleanup outside fixture directory.' }
    Remove-Item -LiteralPath $root -Recurse -Force
}
