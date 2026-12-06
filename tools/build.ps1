param([string]$Zig = $(if ($env:SENDA_ZIG) { $env:SENDA_ZIG } else { 'zig' }))
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$compiler = (Get-Command $Zig -ErrorAction Stop).Source
if ((& $compiler version) -ne '0.17.1') { throw 'Use Zig 0.17.1 to build this release.' }
New-Item -ItemType Directory -Force (Join-Path $root '..\tests\build') | Out-Null
Push-Location $root
try {
    & $compiler c++ -std=c++20 -Oz -s -static -target x86_64-windows-gnu -municode -DNDEBUG -Wall -Wextra -Wpedantic src/main.cpp src/language.cpp src/condition.cpp src/source.cpp src/desktop.cpp src/window.cpp src/text.cpp -luser32 -lshell32 -lole32 -o ../tests/build/senda.exe
    if ($LASTEXITCODE -ne 0) { throw 'Native build failed.' }
    & $compiler c++ -std=c++20 -Oz -s -static -target x86_64-windows-gnu -municode '-Wl,--subsystem,windows' -DSENDA_GUI -DNDEBUG -Wall -Wextra -Wpedantic src/main.cpp src/language.cpp src/condition.cpp src/source.cpp src/desktop.cpp src/window.cpp src/text.cpp -luser32 -lshell32 -lole32 -o ../tests/build/senda-run.exe
    if ($LASTEXITCODE -ne 0) { throw 'Windows launcher build failed.' }
    $exe = Get-Item -LiteralPath '../tests/build/senda.exe'
    Write-Output "Built senda.exe ($($exe.Length) bytes)."
} finally { Pop-Location }
