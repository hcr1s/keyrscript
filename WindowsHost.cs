using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text.RegularExpressions;
using System.Windows.Forms;

namespace KeyRScript;

public sealed class WindowsHost : Form
{
    private const int WmHotkey = 0x0312;
    private readonly Script _script;
    private readonly Dictionary<int, Statement> _hotkeys = new();
    private readonly Dictionary<string, string> _variables = new(StringComparer.OrdinalIgnoreCase);
    private bool _busy;

    public WindowsHost(Script script)
    {
        _script = script;
        ShowInTaskbar = false;
        WindowState = FormWindowState.Minimized;
        Opacity = 0;
    }

    public void Run() => Application.Run(this);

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
                var (modifiers, key) = ParseHotkey(statement);
                if (!RegisterHotKey(Handle, id, modifiers, key)) throw new ScriptException(statement.Line, "Hotkey could not be registered (in use or invalid).");
                _hotkeys.Add(id++, statement);
            }
            await ExecuteAsync(_script.Statements.Where(s => s.Command != "hotkey").ToArray());
            _busy = false;
            if (_hotkeys.Count == 0) Close();
        }
        catch (Exception ex) { Fail(ex); }
    }

    protected override void WndProc(ref Message m)
    {
        if (m.Msg == WmHotkey && _hotkeys.TryGetValue(m.WParam.ToInt32(), out var statement))
        {
            if (!_busy) _ = RunHotkeyAsync(statement);
            return;
        }
        base.WndProc(ref m);
    }

    private async Task RunHotkeyAsync(Statement statement)
    {
        _busy = true;
        try { await ExecuteAsync(statement.Body); }
        catch (Exception ex) { Fail(ex); }
        finally { _busy = false; }
    }

    protected override void OnFormClosed(FormClosedEventArgs e)
    {
        foreach (int id in _hotkeys.Keys) UnregisterHotKey(Handle, id);
        base.OnFormClosed(e);
    }

    private async Task ExecuteAsync(IReadOnlyList<Statement> statements)
    {
        foreach (var statement in statements)
        {
                string[] args = statement.Arguments.Select(value => Expand(value, statement.Line)).ToArray();
                switch (statement.Command)
                {
                    case "let": _variables[args[0]] = args[1]; break;
                    case "print": Console.WriteLine(args[0]); break;
                    // shortcut: SendKeys cannot target elevated apps or every Unicode control, upgrade to SendInput for broad text input.
                    case "send": SendKeys.SendWait(EscapeSendKeys(args[0])); break;
                    case "sleep": await Task.Delay(ParseInt(args[0], statement.Line, 0, 3_600_000)); break;
                    case "click":
                        mouse_event(0x0002, 0, 0, 0, UIntPtr.Zero);
                        mouse_event(0x0004, 0, 0, 0, UIntPtr.Zero);
                        break;
                    case "move": Cursor.Position = new System.Drawing.Point(ParseInt(args[0], statement.Line, -32768, 32767), ParseInt(args[1], statement.Line, -32768, 32767)); break;
                    case "clipboard": Clipboard.SetText(args[0]); break;
                    case "run": Process.Start(new ProcessStartInfo(args[0]) { UseShellExecute = true }); break;
                    case "repeat":
                        int count = ParseInt(args[0], statement.Line, 0, 10_000);
                        for (int i = 0; i < count; i++) await ExecuteAsync(statement.Body);
                        break;
                    case "if":
                        string left = args[0].Equals("clipboard", StringComparison.OrdinalIgnoreCase) ? Clipboard.GetText() : args[0];
                        bool same = string.Equals(left, args[2], StringComparison.Ordinal);
                        if (same == (args[1] == "==")) await ExecuteAsync(statement.Body);
                        break;
                }
        }
    }

    private string Expand(string value, int line) => Regex.Replace(value, @"\$\{([A-Za-z_][A-Za-z_0-9]*)\}", match =>
        _variables.TryGetValue(match.Groups[1].Value, out var result) ? result : throw new ScriptException(line, $"Unknown variable '{match.Groups[1].Value}'."));

    private static int ParseInt(string value, int line, int min, int max) =>
        int.TryParse(value, out int result) && result >= min && result <= max ? result : throw new ScriptException(line, $"Expected an integer from {min} to {max}.");

    private static (uint, uint) ParseHotkey(Statement statement)
    {
        uint modifiers = 0;
        string[] parts = statement.Arguments[0].Split('+');
        foreach (string part in parts[..^1])
            modifiers |= part.ToLowerInvariant() switch
            {
                "ctrl" or "control" => 0x0002u, "alt" => 0x0001u, "shift" => 0x0004u, "win" => 0x0008u,
                _ => throw new ScriptException(statement.Line, $"Unknown modifier '{part}'.")
            };
        if (parts.Length == 0 || !Enum.TryParse<Keys>(parts[^1], true, out var key) || key == Keys.None)
            throw new ScriptException(statement.Line, "Invalid hotkey key.");
        return (modifiers | 0x4000, (uint)key);
    }

    private static string EscapeSendKeys(string value) => string.Concat(value.Select(c => c switch
    {
        '{' => "{{}", '}' => "{}}", '+' => "{+}", '^' => "{^}", '%' => "{%}", '~' => "{~}", '(' => "{(}", ')' => "{)}", _ => c.ToString()
    }));

    private void Fail(Exception ex)
    {
        Console.Error.WriteLine(ex.Message);
        Environment.ExitCode = 1;
        Close();
    }

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool RegisterHotKey(IntPtr window, int id, uint modifiers, uint key);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool UnregisterHotKey(IntPtr window, int id);

    [DllImport("user32.dll")]
    private static extern void mouse_event(uint flags, uint dx, uint dy, uint data, UIntPtr extraInfo);
}
