$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Windows.Forms;
public sealed class SendaMouseForm : Form {
    public readonly int[] Down = new int[5], Up = new int[5];
    public int Vertical, Horizontal;
    public bool DragMoved;
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr window);
    [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc callback, IntPtr data);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr window, out uint pid);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr window, System.Text.StringBuilder text, int length);
    [DllImport("user32.dll")] static extern bool PostMessage(IntPtr window, uint message, IntPtr wp, IntPtr lp);
    delegate bool EnumProc(IntPtr window, IntPtr data);
    public static bool StopScript(int pid) {
        bool stopped = false;
        EnumWindows((window, data) => {
            uint owner;
            GetWindowThreadProcessId(window, out owner);
            var name = new System.Text.StringBuilder(128);
            GetClassName(window, name, name.Capacity);
            if (owner == pid && name.ToString() == "SendaMessageWindow") {
                stopped = PostMessage(window, 0x0012, IntPtr.Zero, IntPtr.Zero);
                return false;
            }
            return true;
        }, IntPtr.Zero);
        return stopped;
    }
    protected override void WndProc(ref Message m) {
        int index = -1; bool down = false;
        switch (m.Msg) {
            case 0x0201: case 0x0203: index=0; down=true; break;
            case 0x0202: index=0; break;
            case 0x0204: case 0x0206: index=1; down=true; break;
            case 0x0205: index=1; break;
            case 0x0207: case 0x0209: index=2; down=true; break;
            case 0x0208: index=2; break;
            case 0x020B: case 0x020D: index=((m.WParam.ToInt64()>>16)&0xffff)==1 ? 3 : 4; down=true; break;
            case 0x020C: index=((m.WParam.ToInt64()>>16)&0xffff)==1 ? 3 : 4; break;
            case 0x020A: Vertical += (short)(m.WParam.ToInt64()>>16); break;
            case 0x020E: Horizontal += (short)(m.WParam.ToInt64()>>16); break;
            case 0x0200: if ((m.WParam.ToInt64() & 2)!=0) DragMoved=true; break;
        }
        if (index>=0) { if (down) Down[index]++; else Up[index]++; }
        // Consume context-menu and extra-button messages within this disposable target.
        if (m.Msg==0x007B || m.Msg==0x020B || m.Msg==0x020C || m.Msg==0x020D) { m.Result=(IntPtr)1; return; }
        base.WndProc(ref m);
    }
}
'@ -ReferencedAssemblies System.Windows.Forms,System.Drawing
$exe = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\tests\build\senda.exe'))
$path = Join-Path $env:TEMP ('senda-mouse-' + [guid]::NewGuid().ToString('N') + '.senda')
$form = New-Object SendaMouseForm
$form.Text = 'Senda mouse input check'
$form.Width = 450
$form.Height = 300
$form.TopMost = $true
$cursorBefore = [Windows.Forms.Cursor]::Position
$state = @{ Process=$null; Out=$null; Err=$null; Case=0; Failure=$null; Complete=$false; Closing=$false; Stopped=$false; ExitAt=-1L; Clock=[Diagnostics.Stopwatch]::StartNew() }
$timer = New-Object Windows.Forms.Timer
$timer.Interval = 20
$abort = {
    param($message)
    $state.Failure = $message
    $state.Closing = $true
    if ($state.Process -and -not $state.Process.HasExited) { [void][SendaMouseForm]::StopScript($state.Process.Id) }
    $form.Close()
}
$form.Add_Deactivate({ if ($state.Process -and -not $state.Closing) { & $abort 'Focus changed during the mouse test.' } })
$timer.Add_Tick({
    try {
        if ($state.Closing) { return }
        if ($state.Clock.ElapsedMilliseconds -gt 20000) { & $abort 'Mouse test timed out.'; return }
        if (-not $state.Process) {
            [void][SendaMouseForm]::SetForegroundWindow($form.Handle)
            if ([SendaMouseForm]::GetForegroundWindow() -ne $form.Handle) {
                if ($state.Clock.ElapsedMilliseconds -gt 1500) { & $abort 'Mouse test could not obtain focus; no input was sent.' }
                return
            }
            $point = $form.PointToScreen([Drawing.Point]::new(80, 80))
            [Windows.Forms.Cursor]::Position = $point
            $x = $point.X + 80; $y = $point.Y + 50
            $source = switch ($state.Case) {
                0 { @'
click()
click("right")
click("middle")
click("x1")
click("x2")
mousedown("left")
mousedown("left")
mouseup("left")
scroll(2)
scroll(-1)
scrollx(-2)
mousepos(oldX, oldY)
moverel(10, 15)
mousepos(newX, newY)
calc expectedX oldX + 10
calc expectedY oldY + 15
if newX == expectedX and newY == expectedY {
  print("relative")
}
'@ + "`ndrag($x, $y, 250, `"right`")`nmousedown(`"x1`")`nexit()" }
                1 { 'mousedown("middle")' + "`nprint(missing)" }
                2 { "drag($x, $y, 60000, `"x2`")`nprint(`"should not run`")" }
                3 { 'mousedown("left")' + "`nclick(`"left`")" }
                4 { 'mousedown("right")' + "`ndrag($x, $y, 0, `"right`")" }
            }
            [IO.File]::WriteAllText($path, $source)
            $process = New-Object Diagnostics.Process
            $process.StartInfo.FileName = $exe
            $process.StartInfo.Arguments = '"' + $path + '"'
            $process.StartInfo.UseShellExecute = $false
            $process.StartInfo.CreateNoWindow = $true
            $process.StartInfo.RedirectStandardOutput = $true
            $process.StartInfo.RedirectStandardError = $true
            if (-not $process.Start()) { throw 'Mouse script could not start.' }
            $state.Process = $process
            $state.Out = $process.StandardOutput.ReadToEndAsync()
            $state.Err = $process.StandardError.ReadToEndAsync()
            $state.ExitAt = -1L
            return
        }
        if ($state.Case -eq 2 -and $form.Down[4] -ge 2 -and -not $state.Stopped) {
            if (-not [SendaMouseForm]::StopScript($state.Process.Id)) { throw 'Could not cancel the active drag.' }
            $state.Stopped = $true
        }
        if (-not $state.Process.HasExited) { return }
        if ($state.ExitAt -lt 0) { $state.ExitAt = $state.Clock.ElapsedMilliseconds }
        if ($state.Clock.ElapsedMilliseconds - $state.ExitAt -lt 150 -or -not $state.Out.IsCompleted -or -not $state.Err.IsCompleted) { return }
        $out = $state.Out.Result.Trim(); $err = $state.Err.Result
        $expectedExit = if ($state.Case -in @(1,3,4)) { 1 } else { 0 }
        if ($state.Process.ExitCode -ne $expectedExit) { throw "Unexpected mouse exit: $($state.Process.ExitCode) $err" }
        if ($state.Case -eq 0 -and ($out -ne 'relative' -or $err -ne '' -or $form.Vertical -ne 120 -or $form.Horizontal -ne -240 -or -not $form.DragMoved)) { throw "Mouse events or relative/drag movement failed: $out $err" }
        if ($state.Case -eq 1 -and $err -notmatch "Unknown variable 'missing'") { throw 'Expected variable error after button press.' }
        if ($state.Case -eq 2 -and (-not $state.Stopped -or $out -ne '' -or $err -ne '')) { throw 'Drag did not cancel cleanly.' }
        if ($state.Case -eq 3 -and $err -notmatch 'Cannot click') { throw 'Click did not protect held button.' }
        if ($state.Case -eq 4 -and $err -notmatch 'Cannot drag') { throw 'Drag did not protect held button.' }
        for ($i=0; $i -lt 5; $i++) {
            if ($form.Down[$i] -ne $form.Up[$i]) { throw "Mouse button $i was not released (down $($form.Down[$i]), up $($form.Up[$i]))." }
        }
        if ($state.Case -eq 0 -and (($form.Down -join ',') -ne '2,2,1,2,1')) { throw "Unexpected button counts: $($form.Down -join ',')" }
        $state.Process.Dispose(); $state.Process = $null
        $state.Case++
        if ($state.Case -eq 5) { $state.Complete=$true; $state.Closing=$true; $form.Close() }
    } catch { & $abort $_.Exception.Message }
})
$form.Add_Shown({ $timer.Start() })
try { [void]$form.ShowDialog() }
finally {
    $state.Closing=$true
    $timer.Stop(); $timer.Dispose()
    if ($state.Process) {
        if (-not $state.Process.HasExited) {
            [void][SendaMouseForm]::StopScript($state.Process.Id)
            if (-not $state.Process.WaitForExit(3000)) { $state.Process.Kill(); [void]$state.Process.WaitForExit(1000) }
        }
        $state.Process.Dispose()
    }
    $form.Dispose()
    [Windows.Forms.Cursor]::Position = $cursorBefore
    Remove-Item -LiteralPath $path -ErrorAction SilentlyContinue
}
if ($state.Failure) { throw $state.Failure }
if (-not $state.Complete) { throw 'Mouse test closed before completion.' }
Write-Output 'Mouse input checks passed: all buttons, wheel axes, relative movement, timed drag, repeated-down suppression, held-button protection, and cleanup on exit/error/cancellation.'
