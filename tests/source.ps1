$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$exe = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\tests\build\senda.exe'))
if (-not (Test-Path -LiteralPath $exe)) { throw 'Build ../tests/build/senda.exe before running source tests.' }
$temporary = [IO.Path]::GetFullPath([IO.Path]::GetTempPath()).TrimEnd('\')
$root = Join-Path $temporary ('senda-sources-' + [guid]::NewGuid().ToString('N'))
[void][IO.Directory]::CreateDirectory($root)
$script:passed = 0

function Write-Fixture([string]$Relative, [string]$Text, [switch]$Bom) {
    $path = [IO.Path]::GetFullPath((Join-Path $root $Relative))
    if (-not $path.StartsWith($root + '\', [StringComparison]::OrdinalIgnoreCase)) { throw 'Fixture escapes its directory.' }
    [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($path))
    [IO.File]::WriteAllText($path, $Text, (New-Object Text.UTF8Encoding([bool]$Bom)))
    return $path
}

function Invoke-Source([string]$Path, [switch]$Check) {
    $process = New-Object Diagnostics.Process
    $started = $false
    try {
        $process.StartInfo.FileName = $exe
        $process.StartInfo.Arguments = $(if ($Check) { '--check ' } else { '' }) + '"' + $Path + '"'
        $process.StartInfo.WorkingDirectory = $temporary
        $process.StartInfo.UseShellExecute = $false
        $process.StartInfo.CreateNoWindow = $true
        $process.StartInfo.RedirectStandardOutput = $true
        $process.StartInfo.RedirectStandardError = $true
        $process.StartInfo.StandardOutputEncoding = [Text.Encoding]::UTF8
        $process.StartInfo.StandardErrorEncoding = [Text.Encoding]::UTF8
        $started = $process.Start()
        if (-not $started) { throw 'Source check process could not start.' }
        $stdout = $process.StandardOutput.ReadToEndAsync()
        $stderr = $process.StandardError.ReadToEndAsync()
        if (-not $process.WaitForExit(10000)) { throw "Source check exceeded 10 seconds: $Path" }
        if (-not [Threading.Tasks.Task]::WaitAll([Threading.Tasks.Task[]]@($stdout, $stderr), 1000)) { throw 'Source check output did not close.' }
        return [pscustomobject]@{
            Code = $process.ExitCode
            Out = $stdout.Result.Replace("`r`n", "`n").TrimEnd([char[]]"`r`n")
            Err = $stderr.Result.Replace("`r`n", "`n").TrimEnd([char[]]"`r`n")
        }
    } finally {
        try { if ($started -and -not $process.HasExited) { $process.Kill(); [void]$process.WaitForExit(1000) } }
        finally { $process.Dispose() }
    }
}

function Assert-SourceOutput([string]$Name, [string]$Path, [string]$Expected) {
    $result = Invoke-Source $Path
    if ($result.Code -ne 0 -or $result.Err -ne '' -or $result.Out -cne $Expected) {
        throw "$Name failed: exit $($result.Code), output '$($result.Out)', error '$($result.Err)'."
    }
    $script:passed++
}

function Assert-SourceError([string]$Name, [string]$Path, [string]$Diagnostic = '') {
    $result = Invoke-Source $Path
    if ($result.Code -eq 0 -or $result.Out -ne '' -or $result.Err -eq '' -or ($Diagnostic -ne '' -and $result.Err -notmatch $Diagnostic)) {
        throw "$Name failed to reject before execution: exit $($result.Code), output '$($result.Out)', error '$($result.Err)'."
    }
    $script:passed++
}

try {
    [void](Write-Fixture 'calls/helper.senda' 'print("included")')
    $callMain = Write-Fixture 'calls/main.senda' 'include("helper.senda")'
    Assert-SourceOutput 'Parenthesized include resolves relative to source' $callMain 'included'

    $unicodeFile = 'nested folder/' + [char]0xE9 + ' helpers.senda'
    [void](Write-Fixture $unicodeFile "function greeting {`nreturn `"hello`"`n}" -Bom)
    $main = Write-Fixture 'unicode main.senda' ('call greeting -> result' + "`n" + 'print "${result}"' + "`ninclude `"$unicodeFile`"") -Bom
    Assert-SourceOutput 'Unicode paths, BOM, and forward cross-file function' $main 'hello'

    [void](Write-Fixture 'relative/shared.senda' "let shared `"world`"`nfunction readShared {`nreturn `${shared}`n}")
    [void](Write-Fixture 'relative/inner/entry.senda' "include ../shared.senda`ncall readShared -> value`nprint `${value}")
    $main = Write-Fixture 'relative-main.senda' 'include relative/inner/entry.senda'
    Assert-SourceOutput 'Paths resolve from including file and share global scope' $main 'world'

    [void](Write-Fixture 'diamond/common.senda' 'print "once"')
    [void](Write-Fixture 'diamond/left.senda' 'include common.senda')
    [void](Write-Fixture 'diamond/right.senda' 'include ./COMMON.senda')
    $main = Write-Fixture 'diamond/main.senda' "include left.senda`ninclude right.senda`ninclude ./common.senda"
    Assert-SourceOutput 'Diamond and alternate casing load a file once' $main 'once'
    $checked = Invoke-Source $main -Check
    if ($checked.Code -ne 0 -or $checked.Err -ne '' -or $checked.Out -ne 'Syntax OK') { throw '--check executed included statements or failed to resolve sources.' }
    $script:passed++

    [void](New-Item -ItemType HardLink -Path (Join-Path $root 'diamond\alias.senda') -Target (Join-Path $root 'diamond\common.senda'))
    $main = Write-Fixture 'diamond/hardlink.senda' "include common.senda`ninclude alias.senda"
    Assert-SourceOutput 'Hard links load one physical source once' $main 'once'

    $main = Write-Fixture 'cycle/main.senda' "print `"unreachable`"`ninclude second.senda"
    [void](Write-Fixture 'cycle/second.senda' 'include ./MAIN.senda')
    Assert-SourceError 'Active include cycle' $main

    $main = Write-Fixture 'missing.senda' "print `"unreachable`"`ninclude missing/file.senda"
    Assert-SourceError 'Missing include precedes execution' $main 'missing\.senda: Line 2:'

    [void](Write-Fixture 'duplicate/one.senda' "function value {`n}")
    [void](Write-Fixture 'duplicate/two.senda' "function Value {`n}")
    $main = Write-Fixture 'duplicate/main.senda' "print `"unreachable`"`ninclude one.senda`ninclude two.senda"
    Assert-SourceError 'Cross-file duplicate functions' $main

    [void](Write-Fixture 'diagnostic/helper.senda' "# line one`n# line two`nunknownCommand")
    $main = Write-Fixture 'diagnostic/main.senda' "print `"unreachable`"`ninclude helper.senda"
    Assert-SourceError 'Included file and line in parser diagnostic' $main '(?s)helper\.senda.*[Ll]ine 3:'

    [void](Write-Fixture 'condition/helper.senda' "# comment`nif true or (1 + ) {`n}")
    $main = Write-Fixture 'condition/main.senda' "print `"unreachable`"`ninclude helper.senda"
    Assert-SourceError 'Included condition is validated before execution' $main '(?s)helper\.senda.*[Ll]ine 2:'

    [void](Write-Fixture 'runtime/helper.senda' "function fail {`nprint `${unknown}`n}")
    $main = Write-Fixture 'runtime/main.senda' "include helper.senda`ncall fail"
    Assert-SourceError 'Included file and line in runtime diagnostic' $main '(?s)helper\.senda.*[Ll]ine 2:'

    [void](Write-Fixture 'math-runtime/helper.senda' "function fail {`ncalc value sqrt(-1)`n}")
    $main = Write-Fixture 'math-runtime/main.senda' "include helper.senda`ncall fail"
    Assert-SourceError 'Included math runtime error retains source location' $main '(?s)helper\.senda.*[Ll]ine 2:'

    [void](Write-Fixture 'math-syntax/helper.senda' "# comment`nif true or unknown(1) > 0 {`n}")
    $main = Write-Fixture 'math-syntax/main.senda' "print `"unreachable`"`ninclude helper.senda"
    Assert-SourceError 'Included invalid skipped math call fails before execution' $main '(?s)helper\.senda.*[Ll]ine 2:'

    $failure = Write-Fixture 'caught/helper.senda' "function fail {`nthrow(`"fixture failure`")`n}"
    $main = Write-Fixture 'caught/main.senda' "include helper.senda`ntry {`ncall fail`n}`ncatch problem {`nprint(problem)`n}"
    Assert-SourceOutput 'Caught errors retain originating included file' $main ($failure + ': Line 2: fixture failure')

    [void](Write-Fixture 'finally/helper.senda' "function fail {`ntry {`n}`nfinally {`nthrow(`"cleanup failed`")`n}`n}")
    $main = Write-Fixture 'finally/main.senda' "include helper.senda`ncall fail"
    Assert-SourceError 'Finally runtime errors retain included source location' $main '(?s)helper\.senda.*[Ll]ine 5:'

    [void](Write-Fixture 'finally-call/helper.senda' "try {`n}`nfinally {`ncall missing`n}")
    $main = Write-Fixture 'finally-call/main.senda' "print `"unreachable`"`ninclude helper.senda"
    Assert-SourceError 'Finally calls are validated before execution' $main '(?s)helper\.senda.*[Ll]ine 4:'

    [void](Write-Fixture 'timer/helper.senda' "function tick {`nprint(`"included timer`")`n}")
    $main = Write-Fixture 'timer/main.senda' "settimer(`"tick`",-1)`ninclude helper.senda"
    Assert-SourceOutput 'Timer resolves callback in included source' $main 'included timer'

    [void](Write-Fixture 'timer-error/helper.senda' "function tick {`nthrow(`"fixture timer failure`")`n}")
    $main = Write-Fixture 'timer-error/main.senda' "settimer(`"tick`",-1)`ninclude helper.senda"
    Assert-SourceError 'Timer errors preserve callback source location' $main '(?s)helper\.senda.*[Ll]ine 2:'

    [void](Write-Fixture 'timer-invalid/helper.senda' "# comment`nsettimer(`"missing`",1)")
    $main = Write-Fixture 'timer-invalid/main.senda' "print `"unreachable`"`ninclude helper.senda"
    Assert-SourceError 'Invalid literal timer callback fails before execution' $main '(?s)helper\.senda.*[Ll]ine 2:'

    $main = Write-Fixture 'invalid-utf8/main.senda' "print `"unreachable`"`ninclude invalid.senda"
    $invalid = Write-Fixture 'invalid-utf8/invalid.senda' ''
    [IO.File]::WriteAllBytes($invalid, [byte[]]@(0xC0, 0xAF))
    Assert-SourceError 'Invalid UTF-8 is rejected before execution' $main

    $main = Write-Fixture 'nested-include.senda' "function invalid {`ninclude missing.senda`n}"
    Assert-SourceError 'Includes must be top level' $main

    $main = Write-Fixture 'directory-include.senda' "print `"unreachable`"`ninclude diagnostic"
    Assert-SourceError 'Included source must be a regular file' $main

    foreach ($depth in @(32, 33)) {
        for ($i = 1; $i -le $depth; $i++) {
            $source = if ($i -eq $depth) { 'print "reached"' } else { 'include file' + ($i + 1) + '.senda' }
            [void](Write-Fixture ("depth$depth/file$i.senda") $source)
        }
        $main = Join-Path $root "depth$depth\file1.senda"
        if ($depth -eq 32) { Assert-SourceOutput '32 active sources are accepted' $main 'reached' }
        else { Assert-SourceError '33 active sources exceed the limit' $main }
    }

    $main = Write-Fixture 'large/main.senda' "print `"unreachable`"`ninclude oversized.senda"
    [void](Write-Fixture 'large/oversized.senda' ('#' + ('x' * (16 * 1024 * 1024))))
    Assert-SourceError 'Per-file byte limit' $main

    $sources = New-Object Collections.Generic.List[string]
    $sources.Add('print "unreachable"')
    for ($i = 1; $i -le 5; $i++) {
        [void](Write-Fixture ("aggregate/part$i.senda") ('#' + ('x' * (13 * 1024 * 1024 - 1))))
        $sources.Add("include part$i.senda")
    }
    $main = Write-Fixture 'aggregate/main.senda' ($sources -join "`n")
    Assert-SourceError 'Aggregate source byte limit' $main

    $sources.Clear()
    $sources.Add('print "unreachable"')
    for ($i = 1; $i -le 256; $i++) {
        [void](Write-Fixture ("unique/part$i.senda") '# empty file')
        $sources.Add("include part$i.senda")
    }
    $main = Write-Fixture 'unique/main.senda' ($sources -join "`n")
    Assert-SourceError '257 unique source files exceed the limit' $main
    $sources.RemoveAt($sources.Count - 1)
    $sources[0] = 'print "accepted"'
    $main = Write-Fixture 'unique/main.senda' ($sources -join "`n")
    Assert-SourceOutput '256 unique source files are accepted' $main 'accepted'

    Write-Output "Senda source checks passed ($script:passed cases)."
} finally {
    $resolved = [IO.Path]::GetFullPath($root)
    if ([IO.Path]::GetDirectoryName($resolved) -cne $temporary -or [IO.Path]::GetFileName($resolved) -notmatch '^senda-sources-[0-9a-f]{32}$') {
        throw 'Refusing cleanup outside the owned fixture directory.'
    }
    Remove-Item -LiteralPath $resolved -Recurse -Force -ErrorAction Stop
}
