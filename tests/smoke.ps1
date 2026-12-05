$ErrorActionPreference = 'Stop'
$project = Join-Path $PSScriptRoot '..\keyrscript.csproj'
$example = Join-Path $PSScriptRoot '..\examples\hello.krs'
$publish = Join-Path $PSScriptRoot '..\publish'
dotnet publish $project -c Release -r win-x64 --self-contained true -p:PublishSingleFile=true -o $publish | Out-Null
if ($LASTEXITCODE -ne 0) { throw 'Publish failed.' }
$exe = Join-Path $publish 'keyrscript.exe'
$output = & $exe $example
if ($LASTEXITCODE -ne 0 -or $output[0] -ne 'Hello world' -or $output[3] -ne 'Condition matched' -or $output.Count -ne 4) { throw 'Runtime smoke check failed.' }
$checked = & $exe --check $example
if ($LASTEXITCODE -ne 0 -or $checked -ne 'Syntax OK') { throw 'Parser smoke check failed.' }
$hotkey = Join-Path $PSScriptRoot '..\examples\hotkey.krs'
$checked = & $exe --check $hotkey
if ($LASTEXITCODE -ne 0 -or $checked -ne 'Syntax OK') { throw 'Hotkey syntax check failed.' }
$invalid = Join-Path $env:TEMP ('keyrscript-invalid-' + [guid]::NewGuid().ToString('N') + '.krs')
try {
    Set-Content -LiteralPath $invalid -Value 'repeat 2 {'
    $ErrorActionPreference = 'Continue'
    $errorText = & $exe --check $invalid 2>&1
    $ErrorActionPreference = 'Stop'
    if ($LASTEXITCODE -eq 0 -or "$errorText" -notmatch 'Line 1: Block is missing a closing brace') { throw 'Invalid syntax was not rejected.' }
} finally { Remove-Item -LiteralPath $invalid -ErrorAction SilentlyContinue }
Write-Output 'KeyRScript smoke checks passed.'
