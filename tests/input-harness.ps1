$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class ForegroundProbe {
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
}
'@

$exe = Join-Path $PSScriptRoot '..\publish\keyrscript.exe'
if (-not (Test-Path -LiteralPath $exe)) { throw 'Run tests/smoke.ps1 first to publish the executable.' }
$scriptPath = Join-Path $env:TEMP ('keyrscript-hardware-' + [guid]::NewGuid().ToString('N') + '.krs')
$longText = ('a' * 127) + '😀'
Set-Content -LiteralPath $scriptPath -Encoding UTF8 -Value @(
    'sleep 250',
    'click',
    'keydown ShiftKey',
    'key A',
    'keyup ShiftKey',
    ('send "' + $longText + '"'),
    'sleep 250',
    'key Ctrl+A',
    'send "éΩ"'
)

$form = New-Object System.Windows.Forms.Form
$form.Text = 'KeyRScript input check'
$form.Width = 360
$form.Height = 120
$box = New-Object System.Windows.Forms.TextBox
$box.Dock = 'Fill'
$form.Controls.Add($box)
$cursorBefore = [System.Windows.Forms.Cursor]::Position
$sawClick = $false
$box.Add_MouseClick({ $sawClick = $true })
$timer = New-Object System.Windows.Forms.Timer
$timer.Interval = 50
$started = $false
$sawIntermediate = $false
$failure = $null
$process = $null
$timer.Add_Tick({
    if (-not $started) {
        $form.Activate()
        $box.Focus() | Out-Null
        if ([ForegroundProbe]::GetForegroundWindow() -ne $form.Handle) {
            $failure = 'Test window could not take focus; no input was sent.'
            $form.Close()
            return
        }
        [System.Windows.Forms.Cursor]::Position = $box.PointToScreen([System.Drawing.Point]::new(20, 10))
        $process = Start-Process -FilePath $exe -ArgumentList ('"' + $scriptPath + '"') -PassThru -WindowStyle Hidden
        $started = $true
        return
    }
    if (-not $process.HasExited) {
        if ($box.Text -eq ('A' + $longText)) { $sawIntermediate = $true }
        if ([ForegroundProbe]::GetForegroundWindow() -ne $form.Handle) {
            $process.Kill()
            $failure = 'Foreground window changed during the input check.'
            $form.Close()
        }
        return
    }
    if ($process.ExitCode -ne 0 -or -not $sawClick -or -not $sawIntermediate -or $box.Text -ne 'éΩ') { $failure = "Input check failed: exit $($process.ExitCode), click $sawClick, intermediate $sawIntermediate, text '$($box.Text)'." }
    $form.Close()
})
$form.Add_Shown({ $timer.Start() })
try { [void]$form.ShowDialog() }
finally {
    $timer.Stop()
    $timer.Dispose()
    $form.Dispose()
    [System.Windows.Forms.Cursor]::Position = $cursorBefore
    Remove-Item -LiteralPath $scriptPath -ErrorAction SilentlyContinue
}
if ($failure) { throw $failure }
Write-Output 'KeyRScript foreground input check passed.'
