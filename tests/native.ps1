param([string]$Zig = $(if ($env:SENDA_ZIG) { $env:SENDA_ZIG } else { 'zig' }))
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$compiler = (Get-Command $Zig -ErrorAction Stop).Source
New-Item -ItemType Directory -Force (Join-Path $root '..\tests\build') | Out-Null
Push-Location $root
try {
    & $compiler c++ -std=c++20 -O1 -static -target x86_64-windows-gnu -Wall -Wextra -Wpedantic tests/native.cpp src/language.cpp src/condition.cpp src/desktop.cpp src/window.cpp src/text.cpp -luser32 -o ../tests/build/native-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'Native test build failed.' }
    & ..\tests\build\native-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'Native tests failed.' }
} finally { Pop-Location }
