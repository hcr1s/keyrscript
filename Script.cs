using System.Text;

namespace KeyRScript;

public sealed class ScriptException(int line, string message) : Exception($"Line {line}: {message}");

internal sealed class ScriptExitException : Exception;

public sealed record Statement(string Command, string[] Arguments, IReadOnlyList<Statement> Body, int Line);

public sealed class Script
{
    private static readonly IReadOnlyDictionary<string, int> Arity = new Dictionary<string, int>(StringComparer.OrdinalIgnoreCase)
    {
        ["let"] = 2, ["send"] = 1, ["sleep"] = 1, ["print"] = 1,
        ["click"] = 0, ["move"] = 2, ["clipboard"] = 1, ["run"] = 1,
        ["repeat"] = 1, ["if"] = 3, ["hotkey"] = 1, ["exit"] = 0,
        ["key"] = 1, ["keydown"] = 1, ["keyup"] = 1
    };

    public IReadOnlyList<Statement> Statements { get; }

    private Script(IReadOnlyList<Statement> statements) => Statements = statements;

    public static Script Parse(string source)
    {
        var root = new List<Statement>();
        var frames = new Stack<(string Command, string[] Args, List<Statement> Parent, List<Statement> Body, int Line)>();
        var current = root;
        int lineNumber = 0;
        foreach (string raw in source.Replace("\r\n", "\n").Split('\n'))
        {
            lineNumber++;
            var tokens = Tokenize(raw, lineNumber);
            if (tokens.Count == 0) continue;
            if (tokens.Count == 1 && tokens[0] == "}")
            {
                if (frames.Count == 0) throw new ScriptException(lineNumber, "Unexpected closing brace.");
                var frame = frames.Pop();
                current = frame.Parent;
                current.Add(new Statement(frame.Command, frame.Args, frame.Body, frame.Line));
                continue;
            }

            bool opens = tokens[^1] == "{";
            if (opens) tokens.RemoveAt(tokens.Count - 1);
            string command = tokens[0].ToLowerInvariant();
            string[] arguments = tokens.Skip(1).ToArray();
            if (!Arity.TryGetValue(command, out int arity)) throw new ScriptException(lineNumber, $"Unknown command '{command}'.");
            if (arguments.Length != arity) throw new ScriptException(lineNumber, $"'{command}' expects {arity} argument(s).");
            bool block = command is "repeat" or "if" or "hotkey";
            if (block != opens) throw new ScriptException(lineNumber, block ? "Expected '{'." : "Unexpected '{'.");
            if (command == "if" && arguments[1] is not ("==" or "!=")) throw new ScriptException(lineNumber, "Use == or != in conditions.");
            if (command == "let" && !System.Text.RegularExpressions.Regex.IsMatch(arguments[0], "^[A-Za-z_][A-Za-z_0-9]*$"))
                throw new ScriptException(lineNumber, "Invalid variable name.");
            if (command == "hotkey" && frames.Count != 0) throw new ScriptException(lineNumber, "Hotkeys must be at the top level.");
            if (command is "key" or "hotkey") WindowsInput.ParseChord(arguments[0], lineNumber);
            if (command is "keydown" or "keyup") WindowsInput.ParseKey(arguments[0], lineNumber);
            if (opens)
            {
                if (frames.Count >= 64) throw new ScriptException(lineNumber, "Blocks cannot nest more than 64 levels.");
                var body = new List<Statement>();
                frames.Push((command, arguments, current, body, lineNumber));
                current = body;
            }
            else current.Add(new Statement(command, arguments, Array.Empty<Statement>(), lineNumber));
        }
        if (frames.Count != 0) throw new ScriptException(frames.Peek().Line, "Block is missing a closing brace.");
        return new Script(root);
    }

    private static List<string> Tokenize(string line, int lineNumber)
    {
        var tokens = new List<string>();
        for (int i = 0; i < line.Length;)
        {
            if (char.IsWhiteSpace(line[i])) { i++; continue; }
            if (line[i] == '#') break;
            if (line[i] == '"')
            {
                var value = new StringBuilder();
                i++;
                bool closed = false;
                while (i < line.Length)
                {
                    char c = line[i++];
                    if (c == '"') { closed = true; break; }
                    if (c == '\\')
                    {
                        if (i == line.Length) throw new ScriptException(lineNumber, "Incomplete escape sequence.");
                        c = line[i++] switch { 'n' => '\n', 't' => '\t', '"' => '"', '\\' => '\\', _ => throw new ScriptException(lineNumber, "Unknown escape sequence.") };
                    }
                    value.Append(c);
                }
                if (!closed) throw new ScriptException(lineNumber, "Unclosed string.");
                tokens.Add(value.ToString());
            }
            else
            {
                int start = i;
                while (i < line.Length && !char.IsWhiteSpace(line[i])) i++;
                tokens.Add(line[start..i]);
            }
        }
        return tokens;
    }
}
