using System.ComponentModel;
using System.Runtime.InteropServices;

namespace KeyRScript;

internal static class WindowsDesktop
{
    private const uint UnicodeText = 13;
    private const int MaxTextBytes = 32 * 1024 * 1024;

    internal static void SetClipboardText(IntPtr owner, string text)
    {
        ArgumentNullException.ThrowIfNull(text);
        if (owner == IntPtr.Zero) throw new ArgumentException("Clipboard writes require an owner window.", nameof(owner));
        if (text.Contains('\0')) throw new ArgumentException("Clipboard text cannot contain a NUL character.", nameof(text));
        if (text.Length >= MaxTextBytes / sizeof(char)) throw new ArgumentException("Clipboard text exceeds 32 MiB.", nameof(text));
        IntPtr memory = text.Length == 0 ? IntPtr.Zero : AllocateText(text);
        try
        {
            WithClipboard(owner, () =>
            {
                if (!EmptyClipboard()) throw Error("Could not clear the clipboard.");
                if (memory != IntPtr.Zero)
                {
                    if (SetClipboardData(UnicodeText, memory) == IntPtr.Zero) throw Error("Could not set clipboard text.");
                    memory = IntPtr.Zero;
                }
                return true;
            });
        }
        finally
        {
            if (memory != IntPtr.Zero) GlobalFree(memory);
        }
    }

    internal static string GetClipboardText(IntPtr owner) => WithClipboard(owner, () =>
    {
        if (!IsClipboardFormatAvailable(UnicodeText)) return "";
        IntPtr memory = GetClipboardData(UnicodeText);
        if (memory == IntPtr.Zero) throw Error("Could not read clipboard text.");
        return ReadText(memory);
    });

    internal static void MoveCursor(int x, int y)
    {
        if (!SetCursorPos(x, y)) throw Error("Could not move the cursor.");
    }

    internal static IntPtr AllocateText(string text)
    {
        int bytes = checked((text.Length + 1) * sizeof(char));
        IntPtr memory = GlobalAlloc(0x0002, (nuint)bytes);
        if (memory == IntPtr.Zero) throw Error("Could not allocate clipboard text.");
        try
        {
            IntPtr pointer = GlobalLock(memory);
            if (pointer == IntPtr.Zero) throw Error("Could not lock clipboard text.");
            bool copied = false;
            try
            {
                Marshal.Copy(text.ToCharArray(), 0, pointer, text.Length);
                Marshal.WriteInt16(pointer, bytes - sizeof(char), 0);
                copied = true;
            }
            finally { Unlock(memory, copied); }
            return memory;
        }
        catch
        {
            GlobalFree(memory);
            throw;
        }
    }

    internal static string ReadText(IntPtr memory)
    {
        nuint bytes = GlobalSize(memory);
        if (bytes == 0) throw Error("Could not determine clipboard text size.");
        if (bytes > MaxTextBytes || bytes % sizeof(char) != 0)
            throw new InvalidDataException("Clipboard text has an invalid size.");
        IntPtr pointer = GlobalLock(memory);
        if (pointer == IntPtr.Zero) throw Error("Could not lock clipboard text.");
        bool copied = false;
        try
        {
            char[] chars = new char[(int)bytes / sizeof(char)];
            Marshal.Copy(pointer, chars, 0, chars.Length);
            int length = Array.IndexOf(chars, '\0');
            if (length < 0) throw new InvalidDataException("Clipboard text is missing its terminator.");
            string text = new(chars, 0, length);
            copied = true;
            return text;
        }
        finally { Unlock(memory, copied); }
    }

    private static T WithClipboard<T>(IntPtr owner, Func<T> action)
    {
        for (int attempt = 0; !OpenClipboard(owner); attempt++)
        {
            if (attempt == 9) throw Error("The clipboard is unavailable or busy.");
            Thread.Sleep(50);
        }
        bool completed = false;
        try
        {
            T result = action();
            completed = true;
            return result;
        }
        finally
        {
            if (!CloseClipboard() && completed) throw Error("Could not close the clipboard.");
        }
    }

    private static void Unlock(IntPtr memory, bool completed)
    {
        bool remainsLocked = GlobalUnlock(memory);
        int error = Marshal.GetLastWin32Error();
        if (!remainsLocked && error != 0 && completed) throw new Win32Exception(error, "Could not unlock clipboard text.");
    }

    private static Win32Exception Error(string message) => new(Marshal.GetLastWin32Error(), message);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool SetCursorPos(int x, int y);
    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool OpenClipboard(IntPtr owner);
    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool CloseClipboard();
    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool EmptyClipboard();
    [DllImport("user32.dll")]
    private static extern bool IsClipboardFormatAvailable(uint format);
    [DllImport("user32.dll", SetLastError = true)]
    private static extern IntPtr GetClipboardData(uint format);
    [DllImport("user32.dll", SetLastError = true)]
    private static extern IntPtr SetClipboardData(uint format, IntPtr memory);
    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern IntPtr GlobalAlloc(uint flags, nuint bytes);
    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern IntPtr GlobalLock(IntPtr memory);
    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool GlobalUnlock(IntPtr memory);
    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern IntPtr GlobalFree(IntPtr memory);
    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern nuint GlobalSize(IntPtr memory);
}
