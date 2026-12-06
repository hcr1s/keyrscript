$ErrorActionPreference = 'Stop'
Add-Type @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class ScriptControlProbe {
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
$exe = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\tests\build\senda.exe'))
foreach ($body in @("while 1 == 1 {`n}", 'sleep 3600000', 'winwait("id:0", 3600000)', 'winwaitactive("id:0", 3600000)',
"try {`nwhile true {`n}`n}`ncatch problem {`nprint(`"unreachable`")`n}`nfinally {`nprint(`"unreachable`")`n}",
"try {`nthrow(`"fixture`")`n}`ncatch problem {`nwhile true {`n}`n}`nfinally {`nprint(`"unreachable`")`n}",
"try {`n}`nfinally {`nwhile true {`n}`n}",
"settimer(`"tick`",3600000)`nfunction tick {`n}",
"settimer(`"tick`",-1)`nfunction tick {`nprint(`"timer ready`")`nwhile true {`n}`n}", @'
call outer -> result
print "should not reach capture"
function outer {
  call inner -> local
  return "${local}"
}
function inner {
  while 1 == 1 {
  }
  return "unreachable"
}
'@)) {
    $path = Join-Path $env:TEMP ('senda-control-' + [guid]::NewGuid().ToString('N') + '.senda')
    $process = New-Object Diagnostics.Process
    $started = $false
    try {
        [IO.File]::WriteAllText($path, "hotkey Ctrl+Alt+F11 {`n  exit`n}`nprint `"ready`"`n" + $body)
        $process.StartInfo.FileName = $exe
        $process.StartInfo.Arguments = '"' + $path + '"'
        $process.StartInfo.UseShellExecute = $false
        $process.StartInfo.CreateNoWindow = $true
        $process.StartInfo.RedirectStandardOutput = $true
        $process.StartInfo.RedirectStandardError = $true
        $started = $process.Start()
        $ready = $process.StandardOutput.ReadLineAsync()
        $stderr = $process.StandardError.ReadToEndAsync()
        if (-not $ready.Wait(5000) -or $ready.Result -ne 'ready') { throw 'Script did not register the stop hotkey and start.' }
        if ($body.Contains('timer ready')) {
            $timerReady = $process.StandardOutput.ReadLineAsync()
            if (-not $timerReady.Wait(5000) -or $timerReady.Result -ne 'timer ready') { throw 'Timer callback did not start.' }
        }
        $remaining = $process.StandardOutput.ReadToEndAsync()
        $window = [ScriptControlProbe]::Find($process.Id)
        if ($window -eq [IntPtr]::Zero) { throw 'Script message window was not found.' }
        if (-not [ScriptControlProbe]::PostMessage($window, 0x0312, [IntPtr]1, [IntPtr]::Zero)) { throw 'Stop message failed.' }
        if (-not $process.WaitForExit(3000)) { throw 'Stop hotkey did not interrupt the busy script.' }
        if (-not $stderr.Wait(1000) -or $stderr.Result -ne '' -or $process.ExitCode -ne 0) { throw 'Interrupted script did not exit cleanly.' }
        if (-not $remaining.Wait(1000) -or $remaining.Result -ne '') { throw 'Interrupted call resumed after stop.' }
    } finally {
        if ($started -and -not $process.HasExited) { $process.Kill(); [void]$process.WaitForExit(1000) }
        $process.Dispose()
        Remove-Item -LiteralPath $path -ErrorAction SilentlyContinue
    }
}
Write-Output 'Senda stop-message checks passed (busy loops, waits, nested functions, error handlers/cleanup, and timer callbacks).'
