using System.Text;
using System.Text.RegularExpressions;

namespace KeyRScript;

public sealed class ScriptException(int line, string message) : Exception($"Line {line}: {message}");
internal sealed class ScriptExitException : Exception;
internal sealed class ScriptReturnException : Exception;
internal sealed class ScriptBreakException : Exception;
internal sealed class ScriptContinueException : Exception;

public sealed record Statement(string Command, string[] Arguments, IReadOnlyList<Statement> Body, int Line,
    IReadOnlyList<Statement>? Otherwise = null);

public sealed class Script
{
    private sealed record Token(string Value, bool Quoted = false);
    private static readonly IReadOnlyDictionary<string, int> Arity = new Dictionary<string, int>
    {
        ["let"] = 2, ["send"] = 1, ["sleep"] = 1, ["print"] = 1,
        ["click"] = 0, ["move"] = 2, ["clipboard"] = 1, ["run"] = 1,
        ["repeat"] = 1, ["if"] = 3, ["while"] = 3, ["else"] = 0,
        ["hotkey"] = 1, ["exit"] = 0, ["return"] = 0, ["break"] = 0, ["continue"] = 0,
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
            if (tokens.Count == 1 && tokens[0] is { Value: "}", Quoted: false })
            {
                if (frames.Count == 0) throw new ScriptException(lineNumber, "Unexpected closing brace.");
                var frame = frames.Pop();
                current = frame.Parent;
                if (frame.Command == "else") current[^1] = current[^1] with { Otherwise = frame.Body };
                else current.Add(new Statement(frame.Command, frame.Args, frame.Body, frame.Line));
                continue;
            }
            bool opens = tokens[^1] is { Value: "{", Quoted: false };
            if (opens) tokens.RemoveAt(tokens.Count - 1);
            if (tokens.Count == 0) throw new ScriptException(lineNumber, "Expected a block command before '{'.");
            string command = tokens[0].Value.ToLowerInvariant();
            string[] arguments = tokens.Skip(1).Select(token => token.Value).ToArray();
            if (command is "function" or "call")
            {
                if (arguments.Length == 0) throw new ScriptException(lineNumber, $"'{command}' expects a function name.");
            }
            else if (command == "calc")
            {
                if (arguments.Length < 2) throw new ScriptException(lineNumber, "'calc' expects a name and expression.");
                arguments = [arguments[0], string.Join(" ", arguments.Skip(1))];
                Arithmetic.Validate(arguments[1], lineNumber);
            }
            else
            {
                if (!Arity.TryGetValue(command, out int arity)) throw new ScriptException(lineNumber, $"Unknown command '{command}'.");
                if (arguments.Length != arity) throw new ScriptException(lineNumber, $"'{command}' expects {arity} argument(s).");
            }
            bool block = command is "repeat" or "if" or "while" or "else" or "hotkey" or "function";
            if (block != opens) throw new ScriptException(lineNumber, block ? "Expected '{'." : "Unexpected '{'.");
            if (command is "if" or "while" && arguments[1] is not ("==" or "!=" or "<" or "<=" or ">" or ">="))
                throw new ScriptException(lineNumber, "Use ==, !=, <, <=, > or >= in conditions.");
            if (command is "let" or "calc" or "function" or "call" && !IsName(arguments[0]))
                throw new ScriptException(lineNumber, "Invalid variable or function name.");
            if (command is "hotkey" or "function" && frames.Count != 0)
                throw new ScriptException(lineNumber, $"'{command}' must be at the top level.");
            if (command == "function" && (arguments.Skip(1).Any(name => !IsName(name)) ||
                arguments.Skip(1).Distinct(StringComparer.OrdinalIgnoreCase).Count() != arguments.Length - 1))
                throw new ScriptException(lineNumber, "Function parameters must be unique names.");
            if (command == "else" && (current.Count == 0 || current[^1].Command != "if" || current[^1].Otherwise != null))
                throw new ScriptException(lineNumber, "'else' must follow an if block.");
            if (command == "return" && !frames.Any(frame => frame.Command == "function"))
                throw new ScriptException(lineNumber, "'return' is only valid inside a function.");
            if (command is "break" or "continue" && !frames.TakeWhile(frame => frame.Command != "function").Any(frame => frame.Command is "repeat" or "while"))
                throw new ScriptException(lineNumber, $"'{command}' is only valid inside a loop.");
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
        var functions = new Dictionary<string, Statement>(StringComparer.OrdinalIgnoreCase);
        foreach (var function in root.Where(statement => statement.Command == "function"))
            if (!functions.TryAdd(function.Arguments[0], function)) throw new ScriptException(function.Line, "Duplicate function name.");
        ValidateCalls(root, functions);
        return new Script(root);
    }

    private static void ValidateCalls(IReadOnlyList<Statement> statements, IReadOnlyDictionary<string, Statement> functions)
    {
        foreach (var statement in statements)
        {
            if (statement.Command == "call")
            {
                if (!functions.TryGetValue(statement.Arguments[0], out var function)) throw new ScriptException(statement.Line, "Unknown function.");
                if (statement.Arguments.Length != function.Arguments.Length) throw new ScriptException(statement.Line, "Wrong number of function arguments.");
            }
            ValidateCalls(statement.Body, functions);
            if (statement.Otherwise != null) ValidateCalls(statement.Otherwise, functions);
        }
    }

    private static bool IsName(string name) => Regex.IsMatch(name, "^[A-Za-z_][A-Za-z_0-9]*$");

    private static List<Token> Tokenize(string line, int lineNumber)
    {
        var tokens = new List<Token>();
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
                if (i < line.Length && !char.IsWhiteSpace(line[i]) && line[i] != '#') throw new ScriptException(lineNumber, "Expected whitespace after a string.");
                tokens.Add(new Token(value.ToString(), true));
            }
            else
            {
                int start = i;
                while (i < line.Length && !char.IsWhiteSpace(line[i]) && line[i] != '#') i++;
                tokens.Add(new Token(line[start..i]));
            }
        }
        return tokens;
    }
}
