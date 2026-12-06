$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class ForegroundProbe {
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
}
'@

$exe = Join-Path $PSScriptRoot '..\..\tests\build\senda.exe'
if (-not (Test-Path -LiteralPath $exe)) { throw 'Run tests/smoke.ps1 first to build the executable.' }
$scriptPath = Join-Path $env:TEMP ('senda-hardware-' + [guid]::NewGuid().ToString('N') + '.senda')
$longText = ('a' * 127) + [char]::ConvertFromUtf32(0x1F600)
$finalText = [string][char]0xE9 + [char]0x3A9
Set-Content -LiteralPath $scriptPath -Encoding UTF8 -Value @(
    'sleep 250',
    'click',
    'let modifier "ShiftKey"',
    'keydown(modifier)',
    'key "A"',
    'keyup(modifier)',
    ('let text "' + $longText + '"'),
    'send(text)',
    'sleep 250',
    'key Ctrl+A',
    'sleep 250',
    ('let finalText "' + $finalText + '"'),
    'send(f"{finalText}")'
)

$form = New-Object System.Windows.Forms.Form
$form.Text = 'Senda input check'
$form.Width = 360
$form.Height = 120
$form.TopMost = $true
$box = New-Object System.Windows.Forms.TextBox
$box.Dock = 'Fill'
$form.Controls.Add($box)
$cursorBefore = [System.Windows.Forms.Cursor]::Position
$state = @{
    Started = $false
    Closing = $false
    Completed = $false
    Passed = $false
    SawClick = $false
    SawIntermediate = $false
    SawSelection = $false
    SawSelectChord = $false
    Failure = $null
    Process = $null
    ErrorRead = $null
    OutputRead = $null
    ExitSeenAt = -1L
    Clock = [System.Diagnostics.Stopwatch]::StartNew()
}
$box.Add_MouseClick({ $state.SawClick = $true })
$box.Add_KeyDown({ param($sender, $eventArgs) if ($eventArgs.Control -and $eventArgs.KeyCode -eq [System.Windows.Forms.Keys]::A) { $state.SawSelectChord = $true } })
$timer = New-Object System.Windows.Forms.Timer
$timer.Interval = 20
$abort = {
    param([string]$message)
    if (-not $state.Failure) { $state.Failure = $message }
    $state.Closing = $true
    if ($state.Started -and -not $state.Process.HasExited) {
        try { $state.Process.Kill() } catch { }
    }
    $form.Close()
}
$form.Add_Deactivate({
    if ($state.Started -and -not $state.Closing) { & $abort 'Foreground window changed during the input check.' }
})
$timer.Add_Tick({
    if ($state.Closing) { return }
    try {
        if ($state.Clock.ElapsedMilliseconds -gt 20000) {
            & $abort 'Input check timed out after 20 seconds.'
            return
        }
        if (-not $state.Started) {
            $form.Activate()
            $box.Focus() | Out-Null
            if ([ForegroundProbe]::GetForegroundWindow() -ne $form.Handle -or -not $box.Focused) {
                if ($state.Clock.ElapsedMilliseconds -lt 1000) { return }
                & $abort 'Test window could not take focus; no input was sent.'
                return
            }
            [System.Windows.Forms.Cursor]::Position = $box.PointToScreen([System.Drawing.Point]::new(20, 10))
            $startInfo = New-Object System.Diagnostics.ProcessStartInfo
            $startInfo.FileName = [System.IO.Path]::GetFullPath($exe)
            $startInfo.Arguments = '"' + $scriptPath + '"'
            $startInfo.UseShellExecute = $false
            $startInfo.CreateNoWindow = $true
            $startInfo.WindowStyle = [System.Diagnostics.ProcessWindowStyle]::Hidden
            $startInfo.RedirectStandardError = $true
            $startInfo.RedirectStandardOutput = $true
            $state.Process = New-Object System.Diagnostics.Process
            $state.Process.StartInfo = $startInfo
            if (-not $state.Process.Start()) { throw 'Input test process did not start.' }
            $state.Started = $true
            $state.ErrorRead = $state.Process.StandardError.ReadToEndAsync()
            $state.OutputRead = $state.Process.StandardOutput.ReadToEndAsync()
            return
        }
        if ([ForegroundProbe]::GetForegroundWindow() -ne $form.Handle) {
            & $abort 'Foreground window changed during the input check.'
            return
        }
        if ($box.Text -eq ('A' + $longText)) { $state.SawIntermediate = $true }
        if ($box.SelectionLength -eq ('A' + $longText).Length) { $state.SawSelection = $true }
        if (-not $state.Process.HasExited) { return }
        if ($state.ExitSeenAt -lt 0) { $state.ExitSeenAt = $state.Clock.ElapsedMilliseconds }
        if ($state.Clock.ElapsedMilliseconds - $state.ExitSeenAt -lt 100 -or -not $state.ErrorRead.IsCompleted) { return }
        $stderr = $state.ErrorRead.GetAwaiter().GetResult()
        if ($state.Process.ExitCode -ne 0 -or -not [string]::IsNullOrWhiteSpace($stderr) -or -not $state.SawClick -or -not $state.SawIntermediate -or -not $state.SawSelection -or $box.Text -ne $finalText) {
            & $abort "Input check failed: exit $($state.Process.ExitCode), click $($state.SawClick), intermediate $($state.SawIntermediate), chord $($state.SawSelectChord), selection $($state.SawSelection), text '$($box.Text)', stderr '$stderr'."
            return
        }
        $state.Completed = $true
        $state.Passed = $true
        $state.Closing = $true
        $form.Close()
    } catch {
        & $abort $_.Exception.Message
    }
})
$form.Add_Shown({ $timer.Start() })
try { [void]$form.ShowDialog() }
finally {
    $state.Closing = $true
    $timer.Stop()
    $timer.Dispose()
    if ($state.Process) {
        try {
            if ($state.Started) {
                if (-not $state.Process.HasExited) { $state.Process.Kill() }
                if (-not $state.Process.WaitForExit(2000)) { throw 'Input test process did not stop.' }
            }
        } catch { $state.Failure = "Input check cleanup failed: $($_.Exception.Message)" }
        finally { $state.Process.Dispose() }
    }
    $form.Dispose()
    [System.Windows.Forms.Cursor]::Position = $cursorBefore
    Remove-Item -LiteralPath $scriptPath -ErrorAction SilentlyContinue
}
if ($state.Failure) { throw $state.Failure }
if (-not $state.Completed -or -not $state.Passed) { throw 'Input check closed before it completed.' }
Write-Output 'Senda foreground input check passed.'
