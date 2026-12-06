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
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr hwnd, uint message, IntPtr wparam, IntPtr lparam);
    public static IntPtr Find(int pid) {
        IntPtr found = IntPtr.Zero;
        EnumWindows((hwnd, data) => {
            uint owner;
            GetWindowThreadProcessId(hwnd, out owner);
            var title = new StringBuilder(128);
            GetWindowText(hwnd, title, title.Capacity);
            if (owner == pid && title.ToString() == "Senda") { found = hwnd; return false; }
            return true;
        }, IntPtr.Zero);
        return found;
    }
}
'@
$exe = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\tests\build\senda-run.exe'))
$bytes = [IO.File]::ReadAllBytes($exe)
$pe = [BitConverter]::ToInt32($bytes, 0x3c)
if ([BitConverter]::ToUInt16($bytes, $pe + 24 + 68) -ne 2) { throw 'Launcher must use the Windows GUI subsystem.' }
$script = Join-Path ([IO.Path]::GetTempPath()) ('senda-launcher-' + [guid]::NewGuid().ToString('N') + '.senda')
$process = New-Object Diagnostics.Process
$started = $false
try {
    [IO.File]::WriteAllText($script, "hotkey Ctrl+Alt+F11 {`n  exit`n}`nprint ready`n")
    $process.StartInfo.FileName = $exe
    $process.StartInfo.Arguments = '--launch "' + $script + '"'
    $process.StartInfo.UseShellExecute = $false
    $started = $process.Start()
    $window = [IntPtr]::Zero
    for ($i = 0; $i -lt 100 -and $window -eq [IntPtr]::Zero -and -not $process.HasExited; $i++) {
        $window = [SendaLauncherProbe]::Find($process.Id)
        if ($window -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 20 }
    }
    if ($window -eq [IntPtr]::Zero -or $process.HasExited) { throw 'GUI launcher did not stay active with a hotkey.' }
    if (-not [SendaLauncherProbe]::PostMessage($window, 0x0312, [IntPtr]1, [IntPtr]::Zero)) { throw 'Stop message failed.' }
    if (-not $process.WaitForExit(3000) -or $process.ExitCode -ne 0) { throw 'GUI launcher did not stop cleanly.' }
    Write-Output 'GUI launcher checks passed (no console subsystem, active hotkey, clean exit).'
} finally {
    if ($started -and -not $process.HasExited) { $process.Kill(); [void]$process.WaitForExit(1000) }
    $process.Dispose()
    Remove-Item -LiteralPath $script -ErrorAction SilentlyContinue
}
