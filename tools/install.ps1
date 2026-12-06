$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$source = if (Test-Path -LiteralPath (Join-Path $root 'senda.exe')) { Join-Path $root 'senda.exe' } else { Join-Path $root '..\tests\build\senda.exe' }
if (-not (Test-Path -LiteralPath $source)) { throw 'Place senda.exe beside tools/ or build it first.' }
$folder = Join-Path $env:LOCALAPPDATA 'Senda'
[void][IO.Directory]::CreateDirectory($folder)
$installed = Join-Path $folder 'senda.exe'
Copy-Item -LiteralPath $source -Destination $installed -Force
$launcherSource = if (Test-Path -LiteralPath (Join-Path $root 'senda-run.exe')) { Join-Path $root 'senda-run.exe' } else { Join-Path $root '..\tests\build\senda-run.exe' }
if (-not (Test-Path -LiteralPath $launcherSource)) { throw 'senda-run.exe is required for double-click scripts.' }
$launcher = Join-Path $folder 'senda-run.exe'
Copy-Item -LiteralPath $launcherSource -Destination $launcher -Force
$classes = 'HKCU:\Software\Classes'
$extension = Join-Path $classes '.senda'
$progId = Join-Path $classes 'Senda.Script'
$state = 'HKCU:\Software\Senda'
[void](New-Item -Path $extension -Force)
[void](New-Item -Path $progId -Force)
[void](New-Item -Path $state -Force)
$previous = (Get-Item -LiteralPath $extension).GetValue('', '')
if ($previous -ne 'Senda.Script' -and -not (Get-ItemProperty -LiteralPath $state -Name PreviousAssociation -ErrorAction SilentlyContinue)) {
    New-ItemProperty -LiteralPath $state -Name PreviousAssociation -Value $previous -PropertyType String -Force | Out-Null
}
Set-Item -LiteralPath $extension -Value 'Senda.Script'
Set-Item -LiteralPath $progId -Value 'Senda script'
[void](New-Item -Path (Join-Path $progId 'DefaultIcon') -Force)
Set-Item -LiteralPath (Join-Path $progId 'DefaultIcon') -Value ('"' + $installed + '",0')
$command = Join-Path $progId 'shell\open\command'
[void](New-Item -Path $command -Force)
Set-Item -LiteralPath $command -Value ('"' + $launcher + '" --launch "%1"')
$edit = Join-Path $progId 'shell\edit\command'
[void](New-Item -Path $edit -Force)
Set-Item -LiteralPath $edit -Value 'notepad.exe "%1"'
$openWith = Join-Path $extension 'OpenWithProgids'
[void](New-Item -Path $openWith -Force)
New-ItemProperty -LiteralPath $openWith -Name 'Senda.Script' -Value '' -PropertyType String -Force | Out-Null
Write-Output "Installed Senda to $installed. Double-click .senda scripts to run them; right-click and choose Edit to open Notepad."
$choice = Get-ItemProperty -LiteralPath 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\FileExts\.senda\UserChoice' -Name ProgId -ErrorAction SilentlyContinue
if ($choice -and $choice.ProgId -ne 'Senda.Script') { Write-Output "Windows currently prefers $($choice.ProgId). Choose Senda in Open with > Choose another app to make it the default." }
