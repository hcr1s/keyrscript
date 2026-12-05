using System.Globalization;

namespace KeyRScript;

internal static class Arithmetic
{
    internal static void Validate(string source, int line) => new Parser(source, line, null).Parse();

    internal static string Evaluate(string source, int line, Func<string, string> readVariable) =>
        new Parser(source, line, readVariable).Parse().ToString("R", CultureInfo.InvariantCulture);

    private sealed class Parser(string source, int line, Func<string, string>? readVariable)
    {
        private int _position;

        internal double Parse()
        {
            double result = Additive(0);
            SkipWhitespace();
            if (_position != source.Length) throw Error($"Unexpected '{source[_position]}' in arithmetic expression.");
            return result;
        }

        private double Additive(int depth)
        {
            double result = Multiplicative(depth);
            while (true)
            {
                SkipWhitespace();
                char op = Current;
                if (op is not ('+' or '-')) return result;
                _position++;
                double right = Multiplicative(depth);
                if (readVariable != null) result = Finite(op == '+' ? result + right : result - right);
            }
        }

        private double Multiplicative(int depth)
        {
            double result = Unary(depth);
            while (true)
            {
                SkipWhitespace();
                char op = Current;
                if (op is not ('*' or '/' or '%')) return result;
                _position++;
                double right = Unary(depth);
                if (readVariable == null) continue;
                if (op is '/' or '%' && right == 0) throw Error("Division or remainder by zero.");
                result = Finite(op switch { '*' => result * right, '/' => result / right, _ => result % right });
            }
        }

        private double Unary(int depth)
        {
            if (depth > 64) throw Error("Arithmetic expressions cannot nest more than 64 levels.");
            SkipWhitespace();
            char token = Current;
            if (token is '+' or '-')
            {
                _position++;
                double value = Unary(depth + 1);
                return readVariable != null && token == '-' ? -value : value;
            }
            if (token == '(')
            {
                _position++;
                double value = Additive(depth + 1);
                SkipWhitespace();
                if (Current != ')') throw Error("Expected ')' in arithmetic expression.");
                _position++;
                return value;
            }
            if (IsDigit(token) || token == '.') return Number();
            if (IsIdentifierStart(token))
            {
                int start = _position++;
                while (IsIdentifierStart(Current) || IsDigit(Current)) _position++;
                string name = source[start.._position];
                return readVariable == null ? 0 : NumericValue(readVariable(name), $"Variable '{name}' must contain a finite number.");
            }
            throw Error("Expected a number, variable, or '(' in arithmetic expression.");
        }

        private double Number()
        {
            int start = _position;
            bool digits = false;
            while (IsDigit(Current)) { digits = true; _position++; }
            if (Current == '.')
            {
                _position++;
                while (IsDigit(Current)) { digits = true; _position++; }
            }
            if (!digits) throw Error("Expected digits in arithmetic number.");
            if (Current is 'e' or 'E')
            {
                _position++;
                if (Current is '+' or '-') _position++;
                int exponent = _position;
                while (IsDigit(Current)) _position++;
                if (_position == exponent) throw Error("Expected digits in arithmetic exponent.");
            }
            return readVariable == null ? 0 : NumericValue(source[start.._position], "Number is outside the finite numeric range.");
        }

        private double NumericValue(string text, string error)
        {
            if (!double.TryParse(text, NumberStyles.Float, CultureInfo.InvariantCulture, out double value) || !double.IsFinite(value))
                throw Error(error);
            return value;
        }

        private double Finite(double value) => double.IsFinite(value) ? value : throw Error("Arithmetic result is outside the finite numeric range.");

        private char Current => _position < source.Length ? source[_position] : '\0';

        private void SkipWhitespace()
        {
            while (_position < source.Length && char.IsWhiteSpace(source[_position])) _position++;
        }

        private ScriptException Error(string message) => new(line, message);

        private static bool IsDigit(char c) => c is >= '0' and <= '9';

        private static bool IsIdentifierStart(char c) => c is >= 'A' and <= 'Z' or >= 'a' and <= 'z' or '_';
    }
}
