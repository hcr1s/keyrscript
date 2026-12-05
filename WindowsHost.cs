using System.Diagnostics;
using System.Globalization;
using System.Runtime.InteropServices;
using System.Text.RegularExpressions;
using System.Windows.Forms;

namespace KeyRScript;

public sealed class WindowsHost : Form
{
    private const int WmHotkey = 0x0312;
    private readonly Script _script;
    private readonly Dictionary<int, Statement> _hotkeys = new();
    private readonly Dictionary<string, Statement> _functions;
    private readonly Dictionary<string, string> _variables = new(StringComparer.OrdinalIgnoreCase);
    private readonly Stack<Dictionary<string, string>> _locals = new();
    private readonly HashSet<Keys> _heldKeys = new();
    private readonly CancellationTokenSource _stop = new();
    private bool _busy;
    private int _steps;
    public int ExitCode { get; private set; }

    public WindowsHost(Script script)
    {
        _script = script;
        Text = "KeyRScript";
        _functions = script.Statements.Where(s => s.Command == "function").ToDictionary(s => s.Arguments[0], StringComparer.OrdinalIgnoreCase);
        ShowInTaskbar = false;
        WindowState = FormWindowState.Minimized;
        Opacity = 0;
    }

    public void Run()
    {
        ConsoleCancelEventHandler handler = (_, e) =>
        {
            e.Cancel = true;
            ExitCode = 130;
            _stop.Cancel();
            if (IsHandleCreated && !IsDisposed)
                try { BeginInvoke(() => Close()); } catch (InvalidOperationException) { }
        };
        Console.CancelKeyPress += handler;
        try { Application.Run(this); }
        finally { Console.CancelKeyPress -= handler; }
    }

    protected override bool ShowWithoutActivation => true;

    protected override async void OnShown(EventArgs e)
    {
        base.OnShown(e);
        Hide();
        try
        {
            _busy = true;
            int id = 1;
            foreach (var statement in _script.Statements.Where(s => s.Command == "hotkey"))
            {
                var (modifiers, key) = WindowsInput.ParseHotkey(statement.Arguments[0], statement.Line);
                if (!RegisterHotKey(Handle, id, modifiers, key)) throw new ScriptException(statement.Line, "Hotkey could not be registered (in use or invalid).");
                _hotkeys.Add(id++, statement);
            }
            await ExecuteAsync(_script.Statements.Where(s => s.Command is not ("hotkey" or "function")).ToArray());
            _busy = false;
            if (_hotkeys.Count == 0) Close();
        }
        catch (ScriptExitException) { Close(); }
        catch (OperationCanceledException) { Close(); }
        catch (Exception ex) { Fail(ex); }
    }

    protected override void WndProc(ref Message m)
    {
        if (m.Msg == WmHotkey && _hotkeys.TryGetValue(m.WParam.ToInt32(), out var statement))
        {
            if (statement.Body.Count == 1 && statement.Body[0].Command == "exit")
            {
                _stop.Cancel();
                Close();
            }
            else if (!_busy) _ = RunHotkeyAsync(statement);
            return;
        }
        base.WndProc(ref m);
    }

    private async Task RunHotkeyAsync(Statement statement)
    {
        _busy = true;
        try
        {
            await WindowsInput.WaitForReleaseAsync(WindowsInput.ParseChord(statement.Arguments[0], statement.Line));
            _stop.Token.ThrowIfCancellationRequested();
            await ExecuteAsync(statement.Body);
        }
        catch (ScriptExitException) { Close(); }
        catch (OperationCanceledException) { Close(); }
        catch (Exception ex) { Fail(ex); }
        finally { _busy = false; }
    }

    protected override void OnFormClosing(FormClosingEventArgs e)
    {
        _stop.Cancel();
        base.OnFormClosing(e);
    }

    protected override void OnFormClosed(FormClosedEventArgs e)
    {
        foreach (int id in _hotkeys.Keys) UnregisterHotKey(Handle, id);
        foreach (Keys key in _heldKeys) try { WindowsInput.SendKey(key, false); } catch { }
        base.OnFormClosed(e);
    }

    private async Task CheckpointAsync()
    {
        _stop.Token.ThrowIfCancellationRequested();
        if (++_steps % 256 == 0) await Task.Delay(1, _stop.Token);
    }

    private async Task ExecuteAsync(IReadOnlyList<Statement> statements)
    {
        foreach (var statement in statements)
        {
            await CheckpointAsync();
            try
            {
                string[] args = statement.Command is "calc" or "while" ? statement.Arguments : statement.Arguments.Select(value => Expand(value, statement.Line)).ToArray();
                switch (statement.Command)
                {
                    case "let": SetVariable(args[0], args[1]); break;
                    case "calc": SetVariable(args[0], Arithmetic.Evaluate(args[1], statement.Line, name => ReadVariable(name, statement.Line))); break;
                    case "print": Console.WriteLine(args[0]); break;
                    case "exit": throw new ScriptExitException();
                    case "return": throw new ScriptReturnException();
                    case "break": throw new ScriptBreakException();
                    case "continue": throw new ScriptContinueException();
                    case "send": WindowsInput.SendText(args[0]); break;
                    case "key": WindowsInput.SendChord(WindowsInput.ParseChord(args[0], statement.Line), _heldKeys); break;
                    case "keydown":
                        var down = WindowsInput.ParseKey(args[0], statement.Line);
                        if (_heldKeys.Add(down)) WindowsInput.SendKey(down, true);
                        break;
                    case "keyup":
                        var up = WindowsInput.ParseKey(args[0], statement.Line);
                        WindowsInput.SendKey(up, false);
                        _heldKeys.Remove(up);
                        break;
                    case "sleep": await Task.Delay(ParseInt(args[0], statement.Line, 0, 3_600_000), _stop.Token); break;
                    case "click": WindowsInput.Click(); break;
                    case "move": Cursor.Position = new System.Drawing.Point(ParseInt(args[0], statement.Line, -32768, 32767), ParseInt(args[1], statement.Line, -32768, 32767)); break;
                    case "clipboard":
                        if (args[0].Length == 0) Clipboard.Clear(); else Clipboard.SetText(args[0]);
                        break;
                    case "run": Process.Start(new ProcessStartInfo(args[0]) { UseShellExecute = true }); break;
                    case "repeat":
                        int count = ParseInt(args[0], statement.Line, 0, 10_000);
                        for (int i = 0; i < count; i++)
                        {
                            await CheckpointAsync();
                            try { await ExecuteAsync(statement.Body); }
                            catch (ScriptContinueException) { }
                            catch (ScriptBreakException) { break; }
                        }
                        break;
                    case "while":
                        while (Compare(args.Select(value => Expand(value, statement.Line)).ToArray(), statement.Line))
                        {
                            await CheckpointAsync();
                            try { await ExecuteAsync(statement.Body); }
                            catch (ScriptContinueException) { }
                            catch (ScriptBreakException) { break; }
                        }
                        break;
                    case "if":
                        if (Compare(args, statement.Line)) await ExecuteAsync(statement.Body);
                        else if (statement.Otherwise != null) await ExecuteAsync(statement.Otherwise);
                        break;
                    case "call":
                        if (_locals.Count >= 64) throw new ScriptException(statement.Line, "Function call depth cannot exceed 64.");
                        var function = _functions[args[0]];
                        var scope = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
                        for (int i = 1; i < args.Length; i++) scope.Add(function.Arguments[i], args[i]);
                        _locals.Push(scope);
                        try { await ExecuteAsync(function.Body); }
                        catch (ScriptReturnException) { }
                        finally { _locals.Pop(); }
                        break;
                }
            }
            catch (Exception ex) when (ex is not (ScriptException or ScriptExitException or ScriptReturnException or ScriptBreakException or ScriptContinueException or OperationCanceledException))
            {
                throw new ScriptException(statement.Line, ex.Message);
            }
        }
    }

    private static bool Compare(string[] args, int line)
    {
        string left = args[0].Equals("clipboard", StringComparison.OrdinalIgnoreCase) ? Clipboard.GetText() : args[0];
        if (args[1] is "==" or "!=") return string.Equals(left, args[2], StringComparison.Ordinal) == (args[1] == "==");
        if (!double.TryParse(left, NumberStyles.Float, CultureInfo.InvariantCulture, out double a) || !double.IsFinite(a) ||
            !double.TryParse(args[2], NumberStyles.Float, CultureInfo.InvariantCulture, out double b) || !double.IsFinite(b))
            throw new ScriptException(line, "Ordered comparisons require finite numbers.");
        return args[1] switch { "<" => a < b, "<=" => a <= b, ">" => a > b, ">=" => a >= b, _ => false };
    }

    private void SetVariable(string name, string value) => (_locals.TryPeek(out var scope) ? scope : _variables)[name] = value;
    private string ReadVariable(string name, int line)
    {
        if (_locals.TryPeek(out var scope) && scope.TryGetValue(name, out var local)) return local;
        return _variables.TryGetValue(name, out var value) ? value : throw new ScriptException(line, $"Unknown variable '{name}'.");
    }
    private string Expand(string value, int line) => Regex.Replace(value, @"\$\{([A-Za-z_][A-Za-z_0-9]*)\}", match => ReadVariable(match.Groups[1].Value, line));
    private static int ParseInt(string value, int line, int min, int max) =>
        int.TryParse(value, NumberStyles.Integer, CultureInfo.InvariantCulture, out int result) && result >= min && result <= max ? result : throw new ScriptException(line, $"Expected an integer from {min} to {max}.");
    private void Fail(Exception ex)
    {
        Console.Error.WriteLine(ex.Message);
        ExitCode = 1;
        Close();
    }
    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool RegisterHotKey(IntPtr window, int id, uint modifiers, uint key);
    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool UnregisterHotKey(IntPtr window, int id);
}
