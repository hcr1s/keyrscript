$ErrorActionPreference = 'Stop'
$project = Join-Path $PSScriptRoot '..\keyrscript.csproj'
$example = Join-Path $PSScriptRoot '..\examples\hello.krs'
$publish = Join-Path $PSScriptRoot '..\publish'
dotnet publish $project -c Release -r win-x64 --self-contained true -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true -p:EnableCompressionInSingleFile=true -o $publish | Out-Null
if ($LASTEXITCODE -ne 0) { throw 'Publish failed.' }
$exe = Join-Path $publish 'keyrscript.exe'
$isolated = Join-Path $env:TEMP ('keyrscript-' + [guid]::NewGuid().ToString('N') + '.exe')
try {
    Copy-Item -LiteralPath $exe -Destination $isolated
    $output = & $isolated $example
} finally { Remove-Item -LiteralPath $isolated -ErrorAction SilentlyContinue }
if ($LASTEXITCODE -ne 0 -or $output[0] -ne 'Hello world' -or $output[3] -ne 'Condition matched' -or $output.Count -ne 4) { throw 'Runtime smoke check failed.' }
$exitScript = Join-Path $env:TEMP ('keyrscript-exit-' + [guid]::NewGuid().ToString('N') + '.krs')
try {
    Set-Content -LiteralPath $exitScript -Value @('print "before"', 'exit', 'print "after"')
    $output = & $exe $exitScript
    if ($LASTEXITCODE -ne 0 -or "$output" -ne 'before') { throw 'Exit statement did not stop execution.' }
} finally { Remove-Item -LiteralPath $exitScript -ErrorAction SilentlyContinue }
$checked = & $exe --check $example
if ($LASTEXITCODE -ne 0 -or $checked -ne 'Syntax OK') { throw 'Parser smoke check failed.' }
$hotkey = Join-Path $PSScriptRoot '..\examples\hotkey.krs'
$checked = & $exe --check $hotkey
if ($LASTEXITCODE -ne 0 -or $checked -ne 'Syntax OK') { throw 'Hotkey syntax check failed.' }
$inputScript = Join-Path $env:TEMP ('keyrscript-input-' + [guid]::NewGuid().ToString('N') + '.krs')
try {
    Set-Content -LiteralPath $inputScript -Value @('keydown ShiftKey', 'keyup ShiftKey', 'key Ctrl+Alt+G')
    $checked = & $exe --check $inputScript
    if ($LASTEXITCODE -ne 0 -or $checked -ne 'Syntax OK') { throw 'Input syntax check failed.' }
    Set-Content -LiteralPath $inputScript -Value 'key Ctrl+NotAKey'
    $ErrorActionPreference = 'Continue'
    $errorText = & $exe --check $inputScript 2>&1
    $ErrorActionPreference = 'Stop'
    if ($LASTEXITCODE -eq 0 -or "$errorText" -notmatch "Line 1: Invalid key 'NotAKey'") { throw 'Invalid key was not rejected.' }
} finally { Remove-Item -LiteralPath $inputScript -ErrorAction SilentlyContinue }
$invalid = Join-Path $env:TEMP ('keyrscript-invalid-' + [guid]::NewGuid().ToString('N') + '.krs')
try {
    Set-Content -LiteralPath $invalid -Value 'repeat 2 {'
    $ErrorActionPreference = 'Continue'
    $errorText = & $exe --check $invalid 2>&1
    $ErrorActionPreference = 'Stop'
    if ($LASTEXITCODE -eq 0 -or "$errorText" -notmatch 'Line 1: Block is missing a closing brace') { throw 'Invalid syntax was not rejected.' }
} finally { Remove-Item -LiteralPath $invalid -ErrorAction SilentlyContinue }
Write-Output 'KeyRScript smoke checks passed.'
