using System.Runtime.InteropServices;
using KeyRScript;

internal static class Program
{
    private static int Main()
    {
        try
        {
            foreach (string value in new[] { "", "Hello \"Unicode\": éΩ😀", new string('x', 8192) })
            {
                IntPtr memory = WindowsDesktop.AllocateText(value);
                try
                {
                    if (WindowsDesktop.ReadText(memory) != value) throw new Exception("Unicode memory roundtrip failed.");
                }
                finally { GlobalFree(memory); }
            }
            IntPtr malformed = GlobalAlloc(0x0002, 8);
            if (malformed == IntPtr.Zero) throw new Exception("Test allocation failed.");
            try
            {
                IntPtr pointer = GlobalLock(malformed);
                if (pointer == IntPtr.Zero) throw new Exception("Test lock failed.");
                int size = checked((int)GlobalSize(malformed));
                for (int i = 0; i < size; i++) Marshal.WriteByte(pointer, i, 0x41);
                GlobalUnlock(malformed);
                Expect<InvalidDataException>(() => WindowsDesktop.ReadText(malformed));
            }
            finally { GlobalFree(malformed); }
            // Validation occurs before OpenClipboard, so these checks cannot touch user data.
            Expect<ArgumentException>(() => WindowsDesktop.SetClipboardText((IntPtr)1, "bad\0text"));
            Expect<ArgumentException>(() => WindowsDesktop.SetClipboardText((IntPtr)1, new string('x', 16 * 1024 * 1024)));
            Console.WriteLine("Native text-memory checks passed (Unicode, empty, malformed and write limits). No clipboard opened.");
            return 0;
        }
        catch (Exception ex) { Console.Error.WriteLine(ex); return 1; }
    }

    private static void Expect<T>(Action action) where T : Exception
    {
        try { action(); } catch (T) { return; }
        throw new Exception($"Expected {typeof(T).Name}.");
    }
    [DllImport("kernel32.dll")] private static extern IntPtr GlobalAlloc(uint flags, nuint bytes);
    [DllImport("kernel32.dll")] private static extern IntPtr GlobalLock(IntPtr memory);
    [DllImport("kernel32.dll")] private static extern bool GlobalUnlock(IntPtr memory);
    [DllImport("kernel32.dll")] private static extern IntPtr GlobalFree(IntPtr memory);
    [DllImport("kernel32.dll")] private static extern nuint GlobalSize(IntPtr memory);
}
