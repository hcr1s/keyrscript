namespace KeyRScript;

internal static class Program
{
    [STAThread]
    private static int Main(string[] args)
    {
        if (args.Length == 1 && args[0] is "--help" or "-h")
        {
            Console.WriteLine("Usage: keyrscript <file.krs> | --check <file.krs>");
            return 0;
        }

        try
        {
            if (args.Length is < 1 or > 2) throw new ArgumentException("Usage: keyrscript <file.krs> | --check <file.krs>");
            bool check = args[0] == "--check";
            if (args.Length == 2 && !check) throw new ArgumentException("Usage: keyrscript <file.krs> | --check <file.krs>");
            string path = check && args.Length == 2 ? args[1] : args[0];
            if (check && args.Length != 2) throw new ArgumentException("Expected a script path after --check.");
            var script = Script.Parse(File.ReadAllText(path));
            if (check) { Console.WriteLine("Syntax OK"); return 0; }
            using var host = new WindowsHost(script);
            host.Run();
            return host.ExitCode;
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or ArgumentException or ScriptException or System.ComponentModel.Win32Exception)
        {
            Console.Error.WriteLine(ex.Message);
            return 1;
        }
    }
}
