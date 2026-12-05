using System.Collections.Concurrent;
using System.ComponentModel;
using System.Runtime.ExceptionServices;
using System.Runtime.InteropServices;

namespace KeyRScript;

internal sealed class WindowsLoop : SynchronizationContext, IDisposable
{
    private const uint WorkMessage = 0x8000;
    private const uint HotkeyMessage = 0x0312;
    private readonly object _gate = new();
    private readonly ConcurrentQueue<(SendOrPostCallback Callback, object? State)> _callbacks = new();
    private readonly int _ownerThread = Environment.CurrentManagedThreadId;
    private bool _stopped;
    private bool _wakePending;
    private bool _started;
    private bool _running;
    private ExceptionDispatchInfo? _startupFailure;

    internal IntPtr Handle { get; private set; }

    internal WindowsLoop()
    {
        Handle = CreateWindowExW(0, "STATIC", "KeyRScript", 0, 0, 0, 0, 0,
            IntPtr.Zero, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero);
        if (Handle == IntPtr.Zero) throw new Win32Exception(Marshal.GetLastWin32Error(), "Could not create the script message window.");
    }

    internal void Run(Func<Task> startup, Action<int> hotkey)
    {
        RequireOwnerThread();
        ArgumentNullException.ThrowIfNull(startup);
        ArgumentNullException.ThrowIfNull(hotkey);
        lock (_gate)
        {
            ObjectDisposedException.ThrowIf(Handle == IntPtr.Zero, this);
            if (_started) throw new InvalidOperationException("The message loop can only run once.");
            _started = _running = true;
        }
        SynchronizationContext? previous = Current;
        SetSynchronizationContext(this);
        try
        {
            if (!IsStopped)
            {
                Task task = startup() ?? throw new InvalidOperationException("Startup must return a task.");
                _ = task.ContinueWith(completed =>
                {
                    if (completed.IsCompletedSuccessfully) return;
                    Exception error = completed.IsCanceled ? new TaskCanceledException(completed)
                        : completed.Exception!.InnerExceptions.Count == 1 ? completed.Exception.InnerException! : completed.Exception;
                    lock (_gate) _startupFailure = ExceptionDispatchInfo.Capture(error);
                    Stop();
                }, CancellationToken.None, TaskContinuationOptions.ExecuteSynchronously, TaskScheduler.Default);
            }
            while (!IsStopped)
            {
                int result = GetMessageW(out var message, IntPtr.Zero, 0, 0);
                if (result == -1) throw new Win32Exception(Marshal.GetLastWin32Error(), "Could not read the script message queue.");
                if (result == 0 || IsStopped) break;
                if (message.Window == Handle && message.Id == WorkMessage) DispatchCallback();
                else if (message.Window == Handle && message.Id == HotkeyMessage) hotkey(unchecked((int)message.WParam));
                else
                {
                    TranslateMessage(ref message);
                    DispatchMessageW(ref message);
                }
            }
            lock (_gate) _startupFailure?.Throw();
        }
        finally
        {
            lock (_gate)
            {
                _stopped = true;
                _running = false;
                _callbacks.Clear();
            }
            SetSynchronizationContext(previous);
        }
    }

    public override void Post(SendOrPostCallback callback, object? state)
    {
        ArgumentNullException.ThrowIfNull(callback);
        lock (_gate)
        {
            if (_stopped || Handle == IntPtr.Zero) return;
            _callbacks.Enqueue((callback, state));
            Wake();
        }
    }

    public override SynchronizationContext CreateCopy() => this;

    internal void Stop()
    {
        lock (_gate)
        {
            if (_stopped || Handle == IntPtr.Zero) return;
            _stopped = true;
            _callbacks.Clear();
            Wake();
        }
    }

    public void Dispose()
    {
        RequireOwnerThread();
        lock (_gate)
        {
            if (Handle == IntPtr.Zero) return;
            if (_running) throw new InvalidOperationException("Stop and finish the message loop before disposing it.");
            _stopped = true;
            _callbacks.Clear();
            if (!DestroyWindow(Handle)) throw new Win32Exception(Marshal.GetLastWin32Error(), "Could not destroy the script message window.");
            Handle = IntPtr.Zero;
        }
    }

    private bool IsStopped { get { lock (_gate) return _stopped; } }

    private void DispatchCallback()
    {
        (SendOrPostCallback Callback, object? State) item;
        lock (_gate)
        {
            _wakePending = false;
            if (_stopped || !_callbacks.TryDequeue(out item)) return;
            if (!_callbacks.IsEmpty) Wake();
        }
        item.Callback(item.State);
    }

    private void Wake()
    {
        if (_wakePending) return;
        if (!PostMessageW(Handle, WorkMessage, UIntPtr.Zero, IntPtr.Zero))
            throw new Win32Exception(Marshal.GetLastWin32Error(), "Could not wake the script message loop.");
        _wakePending = true;
    }

    private void RequireOwnerThread()
    {
        if (Environment.CurrentManagedThreadId != _ownerThread)
            throw new InvalidOperationException("Run and dispose the message loop on its creating thread.");
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct NativeMessage
    {
        public IntPtr Window;
        public uint Id;
        public UIntPtr WParam;
        public IntPtr LParam;
        public uint Time;
        public int X;
        public int Y;
        public uint Private;
    }

    [DllImport("user32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern IntPtr CreateWindowExW(uint extendedStyle, string className, string title, uint style,
        int x, int y, int width, int height, IntPtr parent, IntPtr menu, IntPtr instance, IntPtr parameter);
    [DllImport("user32.dll", SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool DestroyWindow(IntPtr window);
    [DllImport("user32.dll", SetLastError = true)]
    private static extern int GetMessageW(out NativeMessage message, IntPtr window, uint minimum, uint maximum);
    [DllImport("user32.dll")]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool TranslateMessage(ref NativeMessage message);
    [DllImport("user32.dll")]
    private static extern IntPtr DispatchMessageW(ref NativeMessage message);
    [DllImport("user32.dll", SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool PostMessageW(IntPtr window, uint message, UIntPtr wParam, IntPtr lParam);
}
