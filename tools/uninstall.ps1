$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$classes = 'HKCU:\Software\Classes'
$extension = Join-Path $classes '.senda'
$state = 'HKCU:\Software\Senda'
$previous = Get-ItemProperty -LiteralPath $state -Name PreviousAssociation -ErrorAction SilentlyContinue
if (Test-Path -LiteralPath $extension) {
    if ((Get-Item -LiteralPath $extension).GetValue('', '') -eq 'Senda.Script') {
        if ($previous -and $previous.PreviousAssociation) { Set-Item -LiteralPath $extension -Value $previous.PreviousAssociation }
        else { (Get-Item -LiteralPath $extension).DeleteValue('', $false) }
    }
    $openWith = Join-Path $extension 'OpenWithProgids'
    if (Test-Path -LiteralPath $openWith) { (Get-Item -LiteralPath $openWith).DeleteValue('Senda.Script', $false) }
}
$progId = Join-Path $classes 'Senda.Script'
if (Test-Path -LiteralPath $progId) { Remove-Item -LiteralPath $progId -Recurse -Force }
if (Test-Path -LiteralPath $state) { Remove-Item -LiteralPath $state -Recurse -Force }
$installed = Join-Path $env:LOCALAPPDATA 'Senda\senda.exe'
if (Test-Path -LiteralPath $installed) { Remove-Item -LiteralPath $installed -Force }
$launcher = Join-Path $env:LOCALAPPDATA 'Senda\senda-run.exe'
if (Test-Path -LiteralPath $launcher) { Remove-Item -LiteralPath $launcher -Force }
Write-Output 'Removed Senda file association and installed executable.'
