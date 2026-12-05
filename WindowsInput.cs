using System.ComponentModel;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace KeyRScript;

internal static class WindowsInput
{
    private const uint Keyboard = 1;
    private const uint KeyUp = 0x0002;
    private const uint Unicode = 0x0004;
    private const uint MouseLeftDown = 0x0002;
    private const uint MouseLeftUp = 0x0004;

    [StructLayout(LayoutKind.Sequential)]
    private struct Input
    {
        public uint Type;
        public InputData Data;
    }

    [StructLayout(LayoutKind.Explicit)]
    private struct InputData
    {
        [FieldOffset(0)] public KeyboardInput Keyboard;
        [FieldOffset(0)] public MouseInput Mouse;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct KeyboardInput
    {
        public ushort VirtualKey;
        public ushort ScanCode;
        public uint Flags;
        public uint Time;
        public UIntPtr ExtraInfo;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct MouseInput
    {
        public int X;
        public int Y;
        public uint Data;
        public uint Flags;
        public uint Time;
        public UIntPtr ExtraInfo;
    }

    internal static Keys ParseKey(string name, int line)
    {
        if (!Enum.TryParse<Keys>(name, true, out var key) || key is Keys.None or Keys.Control or Keys.Shift or Keys.Alt or
            Keys.LButton or Keys.RButton or Keys.MButton or Keys.XButton1 or Keys.XButton2 ||
            (uint)key > 0xFE || !Enum.IsDefined(key))
            throw new ScriptException(line, $"Invalid key '{name}'.");
        return key;
    }

    internal static Keys[] ParseChord(string chord, int line)
    {
        string[] parts = chord.Split('+');
        if (parts.Length > 5 || parts.Any(string.IsNullOrWhiteSpace)) throw new ScriptException(line, "Invalid key chord.");
        var keys = new List<Keys>();
        foreach (string part in parts[..^1])
        {
            var modifier = part.ToLowerInvariant() switch
            {
                "ctrl" or "control" => Keys.ControlKey,
                "alt" => Keys.Menu,
                "shift" => Keys.ShiftKey,
                "win" => Keys.LWin,
                _ => throw new ScriptException(line, $"Unknown modifier '{part}'.")
            };
            if (keys.Contains(modifier)) throw new ScriptException(line, "Duplicate modifier.");
            keys.Add(modifier);
        }
        var key = ParseKey(parts[^1], line);
        if (keys.Contains(key)) throw new ScriptException(line, "Key repeats a modifier.");
        keys.Add(key);
        return keys.ToArray();
    }

    internal static (uint Modifiers, uint Key) ParseHotkey(string chord, int line)
    {
        Keys[] keys = ParseChord(chord, line);
        uint modifiers = 0;
        foreach (Keys key in keys[..^1])
            modifiers |= key switch
            {
                Keys.ControlKey => 0x0002u, Keys.Menu => 0x0001u,
                Keys.ShiftKey => 0x0004u, Keys.LWin => 0x0008u,
                _ => throw new ScriptException(line, "Invalid hotkey modifier.")
            };
        return (modifiers | 0x4000u, (uint)keys[^1]);
    }

    internal static void SendText(string value)
    {
        for (int start = 0; start < value.Length;)
        {
            int length = Math.Min(128, value.Length - start);
            if (start + length < value.Length && char.IsHighSurrogate(value[start + length - 1])) length--;
            string chunk = value.Substring(start, length);
            start += length;
            var events = new Input[chunk.Length * 2];
            for (int i = 0; i < chunk.Length; i++)
            {
                events[i * 2] = KeyEvent(0, (ushort)chunk[i], Unicode);
                events[i * 2 + 1] = KeyEvent(0, (ushort)chunk[i], Unicode | KeyUp);
            }
            try { Send(events); }
            catch
            {
                foreach (char c in chunk)
                    try { Send([KeyEvent(0, c, Unicode | KeyUp)]); } catch { }
                throw;
            }
        }
    }

    internal static async Task WaitForReleaseAsync(Keys[] keys)
    {
        for (int i = 0; i < 500; i++)
        {
            if (keys.All(key => (GetAsyncKeyState((int)key) & 0x8000) == 0)) return;
            await Task.Delay(10);
        }
        throw new InvalidOperationException("Release the hotkey before its actions can run.");
    }

    internal static void SendChord(Keys[] keys, IReadOnlySet<Keys> heldKeys)
    {
        keys = keys.Where(key => !heldKeys.Contains(key)).ToArray();
        if (keys.Length == 0) return;
        var events = keys.Select(key => KeyEvent((ushort)key, 0, 0))
            .Concat(keys.Reverse().Select(key => KeyEvent((ushort)key, 0, KeyUp))).ToArray();
        try { Send(events); }
        catch
        {
            foreach (Keys key in keys.Reverse())
                try { Send([KeyEvent((ushort)key, 0, KeyUp)]); } catch { }
            throw;
        }
    }

    internal static void SendKey(Keys key, bool down) => Send([KeyEvent((ushort)key, 0, down ? 0u : KeyUp)]);

    internal static void Click()
    {
        try { Send([MouseEvent(MouseLeftDown), MouseEvent(MouseLeftUp)]); }
        catch { try { Send([MouseEvent(MouseLeftUp)]); } catch { } throw; }
    }

    private static Input MouseEvent(uint flags) => new() { Type = 0, Data = new InputData { Mouse = new MouseInput { Flags = flags } } };

    private static Input KeyEvent(ushort key, ushort scan, uint flags) => new()
    {
        Type = Keyboard,
        Data = new InputData { Keyboard = new KeyboardInput { VirtualKey = key, ScanCode = scan, Flags = flags } }
    };

    private static void Send(Input[] events)
    {
        uint sent = SendInput((uint)events.Length, events, Marshal.SizeOf<Input>());
        if (sent != events.Length)
            throw new Win32Exception(Marshal.GetLastWin32Error(), "Windows did not accept synthetic input. Check target elevation and desktop state.");
    }

    [DllImport("user32.dll", SetLastError = true)]
    private static extern uint SendInput(uint count, [In] Input[] events, int size);

    [DllImport("user32.dll")]
    private static extern short GetAsyncKeyState(int key);
}
