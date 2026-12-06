$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
Add-Type @'
using System;
using System.Runtime.InteropServices;
using System.Threading;
public sealed class SendaWindowFixture : IDisposable {
    delegate IntPtr Proc(IntPtr hwnd, uint message, IntPtr wp, IntPtr lp);
    [StructLayout(LayoutKind.Sequential, CharSet=CharSet.Unicode)] struct WndClass {
        public uint style; public Proc proc; public int clsExtra, wndExtra;
        public IntPtr instance, icon, cursor, background;
        public string menu, name;
    }
    [StructLayout(LayoutKind.Sequential)] struct Message {
        public IntPtr hwnd; public uint message; public UIntPtr wp; public IntPtr lp;
        public uint time; public int x, y; public uint extra;
    }
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern ushort RegisterClass(ref WndClass cls);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern bool UnregisterClass(string cls, IntPtr instance);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern IntPtr CreateWindowEx(uint ex, string cls, string title, uint style, int x, int y, int w, int h, IntPtr parent, IntPtr menu, IntPtr instance, IntPtr data);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern IntPtr DefWindowProc(IntPtr hwnd, uint msg, IntPtr wp, IntPtr lp);
    [DllImport("user32.dll")] static extern void PostQuitMessage(int code);
    [DllImport("user32.dll")] static extern bool PostMessage(IntPtr hwnd, uint msg, IntPtr wp, IntPtr lp);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern int GetMessage(out Message msg, IntPtr hwnd, uint low, uint high);
    [DllImport("user32.dll")] static extern bool TranslateMessage(ref Message msg);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern IntPtr DispatchMessage(ref Message msg);
    [DllImport("user32.dll")] static extern bool ShowWindowAsync(IntPtr hwnd, int show);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr hwnd);
    [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr hwnd);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hwnd);
    [DllImport("user32.dll")] public static extern bool AllowSetForegroundWindow(int pid);
    readonly ManualResetEvent ready = new ManualResetEvent(false);
    readonly Thread thread;
    readonly Proc proc;
    public readonly string ClassName = "SendaFixture_" + Guid.NewGuid().ToString("N");
    public readonly string Title;
    public IntPtr Handle, Child;
    public SendaWindowFixture(string title) {
        Title = title;
        proc = (hwnd, msg, wp, lp) => { if (msg == 2) PostQuitMessage(0); return DefWindowProc(hwnd, msg, wp, lp); };
        thread = new Thread(() => {
            var cls = new WndClass { proc=proc, name=ClassName };
            if (RegisterClass(ref cls) == 0) { ready.Set(); return; }
            Handle = CreateWindowEx(0, ClassName, Title, 0x00CF0000, -30000, -30000, 120, 80, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero);
            Child = CreateWindowEx(0, "STATIC", "child", 0x50000000, 0, 0, 10, 10, Handle, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero);
            ready.Set();
            if (Handle != IntPtr.Zero) {
                Message msg;
                while (GetMessage(out msg, IntPtr.Zero, 0, 0) > 0) { TranslateMessage(ref msg); DispatchMessage(ref msg); }
            }
            UnregisterClass(ClassName, IntPtr.Zero);
        });
        thread.IsBackground = true;
        thread.Start();
        if (!ready.WaitOne(5000) || Handle == IntPtr.Zero || Child == IntPtr.Zero) throw new Exception("Window fixture failed to start.");
    }
    public void Show(bool visible) {
        ShowWindowAsync(Handle, visible ? 4 : 0);
        for (int i=0; i<250 && IsWindowVisible(Handle)!=visible; i++) Thread.Sleep(10);
        if (IsWindowVisible(Handle)!=visible) throw new Exception("Fixture visibility did not change.");
    }
    public void Minimize() {
        ShowWindowAsync(Handle, 7);
        for (int i=0; i<250 && !IsIconic(Handle); i++) Thread.Sleep(10);
        if (!IsIconic(Handle)) throw new Exception("Fixture did not minimize.");
    }
    public void Dispose() {
        PostMessage(Handle, 0x0010, IntPtr.Zero, IntPtr.Zero);
        if (!thread.Join(5000)) throw new Exception("Fixture thread did not stop.");
        ready.Dispose();
    }
}
'@
$exe = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..\tests\build\senda.exe'))
$jobs = New-Object Collections.Generic.List[object]
function Start-Script([string]$Source) {
    $path = Join-Path $env:TEMP ('senda-windows-' + [guid]::NewGuid().ToString('N') + '.senda')
    [IO.File]::WriteAllText($path, "print `"ready`"`n" + $Source, (New-Object Text.UTF8Encoding($false)))
    $process = New-Object Diagnostics.Process
    $process.StartInfo.FileName = $exe
    $process.StartInfo.Arguments = '"' + $path + '"'
    $process.StartInfo.UseShellExecute = $false
    $process.StartInfo.CreateNoWindow = $true
    $process.StartInfo.RedirectStandardOutput = $true
    $process.StartInfo.RedirectStandardError = $true
    if (-not $process.Start()) { throw 'Could not start window script.' }
    $job = [pscustomobject]@{ Process=$process; Path=$path; Out=$null; Err=$process.StandardError.ReadToEndAsync() }
    $jobs.Add($job)
    $ready = $process.StandardOutput.ReadLineAsync()
    if (-not $ready.Wait(5000) -or $ready.Result -ne 'ready') {
        $detail = if ($job.Err.Wait(100)) { $job.Err.Result } else { 'No diagnostic received.' }
        throw "Window script did not start: $detail"
    }
    $job.Out = $process.StandardOutput.ReadToEndAsync()
    return $job
}
function Finish-Script($Job, [string]$Expected) {
    if (-not $Job.Process.WaitForExit(5000) -or -not $Job.Out.Wait(1000) -or -not $Job.Err.Wait(1000)) { throw 'Window script hung.' }
    if ($Job.Process.ExitCode -ne 0 -or $Job.Err.Result -ne '' -or $Job.Out.Result.Trim() -cne $Expected) {
        throw "Window script failed: expected '$Expected'; got '$($Job.Out.Result)' '$($Job.Err.Result)'; source: $([IO.File]::ReadAllText($Job.Path))"
    }
}
$fixture = $null
$original = [SendaWindowFixture]::GetForegroundWindow()
try {
    $title = 'Senda window ' + [char]0xE9 + ' ' + [guid]::NewGuid().ToString('N')
    $fixture = New-Object SendaWindowFixture($title)
    $id = $fixture.Handle.ToInt64()
    $fixture.Show($true)
    $selectors = @(('id:'+$id), ('title:'+$title.ToUpperInvariant()), ('class:'+$fixture.ClassName.ToLowerInvariant()))
    foreach ($selector in $selectors) {
        Finish-Script (Start-Script ('winfind found "'+$selector+"`"`nprint `${found}")) ([string]$id)
    }
    $processName = [IO.Path]::GetFileName([Diagnostics.Process]::GetCurrentProcess().MainModule.FileName)
    Finish-Script (Start-Script ('winfind found "exe:'+$processName+"`"`nif `${found} > 0 {`nprint `"found`"`n}")) 'found'
    Finish-Script (Start-Script ('winfind found "id:'+$fixture.Child.ToInt64()+"`"`nprint `${found}")) '0'
    $fixture.Show($false)
    Finish-Script (Start-Script ("winfind found id:$id`nprint `${found}")) '0'
    $job = Start-Script ('winwait "title:'+$title+"`" 3000`nprint `"appeared`"")
    if ($job.Process.WaitForExit(100)) { throw 'Window wait returned before appearance.' }
    $fixture.Show($true)
    Finish-Script $job 'appeared'
    $job = Start-Script ("winwaitclose id:$id 3000`nprint `"gone`"")
    if ($job.Process.WaitForExit(100)) { throw 'Close wait returned while window was visible.' }
    $fixture.Show($false)
    Finish-Script $job 'gone'
    $fixture.Show($true)
    $job = Start-Script ("winwaitclose id:$id 150`nprint `"shouldNotRun`"")
    if (-not $job.Process.WaitForExit(3000) -or -not $job.Out.Wait(1000) -or -not $job.Err.Wait(1000) -or
        $job.Process.ExitCode -eq 0 -or $job.Out.Result -ne '' -or $job.Err.Result -notmatch 'Line 2: Window wait timed out') {
        throw 'Close wait did not stop execution on timeout.'
    }
    $fixture.Minimize()
    Finish-Script (Start-Script ("winfind found id:$id`nprint `${found}")) ([string]$id)
    $job = Start-Script ("sleep 100`nwinactivate id:$id 500`nwinwaitactive id:$id 0`nwinactive active id:$id`nprint `${active}")
    [void][SendaWindowFixture]::AllowSetForegroundWindow($job.Process.Id)
    if (-not $job.Process.WaitForExit(3000) -or -not $job.Out.Wait(1000) -or -not $job.Err.Wait(1000)) { throw 'Activation hung.' }
    if ($job.Process.ExitCode -eq 0) {
        if ($job.Out.Result.Trim() -cne 'true' -or $job.Err.Result -ne '' -or [SendaWindowFixture]::IsIconic($fixture.Handle)) { throw 'Activation returned without restoring the window and confirming focus.' }
        Write-Output 'Window activation and active-window wait verified.'
    } elseif ($job.Err.Result -match 'Line 3: Window activation timed out' -and $job.Out.Result -eq '') {
        Write-Output 'Windows denied activation; timeout and stopped execution verified. Activation success remains untested on this desktop.'
    } else { throw "Unexpected activation result: $($job.Err.Result)" }
    if ([SendaWindowFixture]::GetForegroundWindow() -eq $fixture.Handle) { [void][SendaWindowFixture]::SetForegroundWindow($original) }
    $job = Start-Script ("winwaitclose id:$id 3000`nwinfind found id:$id`nprint `${found}")
    if ($job.Process.WaitForExit(100)) { throw 'Close wait returned before destruction.' }
    $fixture.Dispose()
    $fixture = $null
    Finish-Script $job '0'
    Write-Output 'Window integration checks passed (selectors, visibility, child exclusion, delayed appearance/disappearance, activation outcome). No input sent.'
} finally {
    foreach ($job in $jobs) {
        if (-not $job.Process.HasExited) { $job.Process.Kill(); [void]$job.Process.WaitForExit(1000) }
        $job.Process.Dispose()
        Remove-Item -LiteralPath $job.Path -ErrorAction SilentlyContinue
    }
    if ($fixture) {
        if ([SendaWindowFixture]::GetForegroundWindow() -eq $fixture.Handle) { [void][SendaWindowFixture]::SetForegroundWindow($original) }
        $fixture.Dispose()
    }
}
