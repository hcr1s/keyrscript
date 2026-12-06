param([string]$Zig = $(if ($env:SENDA_ZIG) { $env:SENDA_ZIG } else { 'zig' }))
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$compiler = (Get-Command $Zig -ErrorAction Stop).Source
New-Item -ItemType Directory -Force (Join-Path $root '..\tests\build') | Out-Null
Push-Location $root
try {
    & $compiler c++ -std=c++20 -O1 -static -target x86_64-windows-gnu -DUNICODE -D_UNICODE -Wall -Wextra -Wpedantic -include tests/mouse-shim.hpp tests/mouse.cpp src/main.cpp src/language.cpp src/condition.cpp src/source.cpp src/desktop.cpp src/window.cpp src/text.cpp -luser32 -lshell32 -lole32 -o ../tests/build/mouse-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'Simulated mouse build failed.' }
    & ..\tests\build\mouse-tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'Simulated mouse tests failed.' }
} finally { Pop-Location }
