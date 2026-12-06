$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$exe = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\tests\build\senda.exe'))
$bytes = [IO.File]::ReadAllBytes($exe)
function U16([int]$offset) { [BitConverter]::ToUInt16($bytes, $offset) }
function U32([int]$offset) { [BitConverter]::ToUInt32($bytes, $offset) }
$pe = U32 0x3c
if ((U32 $pe) -ne 0x4550 -or (U16 ($pe + 4)) -ne 0x8664) { throw 'Expected a Windows x64 executable.' }
$optional = $pe + 24
if ((U16 $optional) -ne 0x20b) { throw 'Expected a PE32+ executable.' }
if ((U32 ($optional + 112 + 14 * 8)) -ne 0) { throw 'Executable contains a managed runtime header.' }
$sections = $optional + (U16 ($pe + 20))
function FileOffset([uint32]$rva) {
    for ($i = 0; $i -lt (U16 ($pe + 6)); $i++) {
        $section = $sections + $i * 40
        $address = U32 ($section + 12)
        $size = [Math]::Max((U32 ($section + 8)), (U32 ($section + 16)))
        if ($rva -ge $address -and $rva -lt ($address + $size)) { return (U32 ($section + 20)) + $rva - $address }
    }
    throw 'PE directory is outside its sections.'
}
$imports = @()
$entry = FileOffset (U32 ($optional + 120))
while ((U32 ($entry + 12)) -ne 0) {
    $name = FileOffset (U32 ($entry + 12))
    $end = $name
    while ($bytes[$end] -ne 0) { $end++ }
    $imports += [Text.Encoding]::ASCII.GetString($bytes, $name, $end - $name)
    $entry += 20
}
$allowed = @('kernel32.dll', 'user32.dll', 'shell32.dll', 'ole32.dll', 'msvcrt.dll', 'ntdll.dll', 'advapi32.dll')
foreach ($dll in $imports) {
    $windowsCrt = $dll -match '^api-ms-win-crt-(heap|locale|private|runtime|stdio|string|math|environment|convert|time|multibyte)-l1-1-0\.dll$'
    if ($dll.ToLowerInvariant() -notin $allowed -and -not $windowsCrt) { throw "Unexpected runtime dependency: $dll" }
}
if ((U32 ($optional + 112 + 13 * 8)) -ne 0) { throw 'Unexpected delayed imports; inspect them before release.' }
Write-Output "Standalone binary checks passed: $($bytes.Length) bytes; imports $($imports -join ', ')."
