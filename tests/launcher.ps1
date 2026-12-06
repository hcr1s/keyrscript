$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
Add-Type @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class SendaLauncherProbe {
    private delegate bool EnumProc(IntPtr hwnd, IntPtr data);
    [DllImport("user32.dll")] private static extern bool EnumWindows(EnumProc callback, IntPtr data);
    [DllImport("user32.dll")] private static extern uint GetWindowThreadProcessId(IntPtr hwnd, out uint pid);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] private static extern int GetWindowText(IntPtr hwnd, StringBuilder text, int length);
    [DllImport("user32.dll")] private static extern IntPtr GetWindow(IntPtr hwnd, uint command);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr hwnd);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] private static extern IntPtr SendMessage(IntPtr hwnd, uint message, IntPtr length, StringBuilder text);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr hwnd, uint message, IntPtr wparam, IntPtr lparam);
    public static IntPtr Find(int pid, string caption) {
        IntPtr found = IntPtr.Zero;
        EnumWindows((hwnd, data) => {
            uint owner;
            GetWindowThreadProcessId(hwnd, out owner);
            var title = new StringBuilder(128);
            GetWindowText(hwnd, title, title.Capacity);
            if (owner == pid && title.ToString() == caption) { found = hwnd; return false; }
            return true;
        }, IntPtr.Zero);
        return found;
    }
    public static string Titles(int pid) {
        var result = new StringBuilder();
        EnumWindows((hwnd, data) => {
            uint owner;
            GetWindowThreadProcessId(hwnd, out owner);
            if (owner == pid) { var title = new StringBuilder(128); GetWindowText(hwnd, title, title.Capacity); result.Append('[').Append(title).Append(']'); }
            return true;
        }, IntPtr.Zero);
        return result.ToString();
    }
    public static string Output(IntPtr window) {
        var edit = GetWindow(window, 5);
        if (edit == IntPtr.Zero) return "";
        var text = new StringBuilder(65537);
        SendMessage(edit, 0x000D, (IntPtr)text.Capacity, text);
        return text.ToString();
    }
}
'@
$exe = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\tests\build\senda-run.exe'))
$bytes = [IO.File]::ReadAllBytes($exe)
$pe = [BitConverter]::ToInt32($bytes, 0x3c)
if ([BitConverter]::ToUInt16($bytes, $pe + 24 + 68) -ne 2) { throw 'Launcher must use the Windows GUI subsystem.' }
$script = Join-Path ([IO.Path]::GetTempPath()) ('senda-é-' + [guid]::NewGuid().ToString('N') + '.senda')
$process = New-Object Diagnostics.Process
$started = $false
try {
    [IO.File]::WriteAllText($script, "hotkey(`"^!F11`") {`n  exit()`n}`narg(value,1)`nargcount(count)`nprint(f`"ready: {value}; count: {count}`")`n")
    $process.StartInfo.FileName = $exe
    $process.StartInfo.Arguments = '--launch "' + $script + '" "launch value"'
    $process.StartInfo.UseShellExecute = $true
    $started = $process.Start()
    $window = [IntPtr]::Zero
    for ($i = 0; $i -lt 100 -and $window -eq [IntPtr]::Zero -and -not $process.HasExited; $i++) {
        $window = [SendaLauncherProbe]::Find($process.Id, 'Senda')
        if ($window -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 20 }
    }
    if ($window -eq [IntPtr]::Zero -or $process.HasExited) { throw 'GUI launcher did not stay active with a hotkey.' }
    if (-not [SendaLauncherProbe]::PostMessage($window, 0x8001, [IntPtr]1, [IntPtr]0x0203)) { throw 'Tray double-click failed.' }
    $terminal = [IntPtr]::Zero
    $title = 'Senda terminal - ' + [IO.Path]::GetFileName($script)
    for ($i = 0; $i -lt 100 -and -not $process.HasExited; $i++) {
        $terminal = [SendaLauncherProbe]::Find($process.Id, $title)
        if ($terminal -ne [IntPtr]::Zero -and [SendaLauncherProbe]::IsWindowVisible($terminal)) { break }
        Start-Sleep -Milliseconds 20
    }
    if ($terminal -eq [IntPtr]::Zero -or -not [SendaLauncherProbe]::IsWindowVisible($terminal)) { throw "Named terminal window did not appear: $([SendaLauncherProbe]::Titles($process.Id))" }
    $output = ''
    for ($i = 0; $i -lt 100 -and $output -notmatch 'ready'; $i++) {
        $output = [SendaLauncherProbe]::Output($terminal)
        if ($output -notmatch 'ready') { Start-Sleep -Milliseconds 20 }
    }
    if ($output -notmatch 'ready: launch value; count: 1') { throw 'Terminal did not show script argument output.' }
    if (-not [SendaLauncherProbe]::PostMessage($terminal, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)) { throw 'Close terminal command failed.' }
    for ($i = 0; $i -lt 100 -and [SendaLauncherProbe]::IsWindowVisible($terminal); $i++) { Start-Sleep -Milliseconds 20 }
    if ([SendaLauncherProbe]::IsWindowVisible($terminal) -or $process.HasExited) { throw 'Closing the terminal stopped the script.' }
    if (-not [SendaLauncherProbe]::PostMessage($window, 0x0111, [IntPtr]1, [IntPtr]::Zero)) { throw 'Show terminal menu command failed.' }
    for ($i = 0; $i -lt 100 -and -not [SendaLauncherProbe]::IsWindowVisible($terminal); $i++) { Start-Sleep -Milliseconds 20 }
    if (-not [SendaLauncherProbe]::IsWindowVisible($terminal)) { throw 'Show terminal did not reopen the window.' }
    if (-not [SendaLauncherProbe]::PostMessage($window, 0x0111, [IntPtr]3, [IntPtr]::Zero)) { throw 'Exit tray command failed.' }
    if (-not $process.WaitForExit(3000) -or $process.ExitCode -ne 0) { throw 'GUI launcher did not stop cleanly.' }
    Write-Output 'GUI launcher checks passed (named terminal, retained output, close hides, tray exit).'
} finally {
    if ($started -and -not $process.HasExited) { $process.Kill(); [void]$process.WaitForExit(1000) }
    $process.Dispose()
    Remove-Item -LiteralPath $script -ErrorAction SilentlyContinue
}
