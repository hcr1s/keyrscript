#include "language.hpp"
#include "desktop.hpp"
#include "window.hpp"
#include "text.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <locale.h>
#include <optional>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace senda {

Error::Error(int line, const std::string& message, const std::string& source)
    : std::runtime_error((source.empty() ? "" : source + ": ") + "Line " + std::to_string(line) + ": " + message),
      line(line), detail(message), source(source) {}

namespace {

bool whitespace(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f'; }
bool digit(char c) { return c >= '0' && c <= '9'; }
bool identifierStart(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_'; }

class ArithmeticParser {
    const std::string& source_;
    int line_;
    const std::function<std::string(const std::string&)>& readVariable_;
    std::size_t position_ = 0;

    char current() const { return position_ < source_.size() ? source_[position_] : '\0'; }
    void skipWhitespace() { while (position_ < source_.size() && whitespace(source_[position_])) ++position_; }
    Error error(const std::string& message) const { return Error(line_, message); }
    double finite(double value) const {
        if (!std::isfinite(value)) throw error("Arithmetic result is outside the finite numeric range.");
        return value;
    }

    double additive(int depth) {
        double result = multiplicative(depth);
        for (;;) {
            skipWhitespace();
            char op = current();
            if (op != '+' && op != '-') return result;
            ++position_;
            double right = multiplicative(depth);
            if (readVariable_) result = finite(op == '+' ? result + right : result - right);
        }
    }

    double multiplicative(int depth) {
        double result = unary(depth);
        for (;;) {
            skipWhitespace();
            char op = current();
            if (op != '*' && op != '/' && op != '%') return result;
            ++position_;
            double right = unary(depth);
            if (!readVariable_) continue;
            if ((op == '/' || op == '%') && right == 0) throw error("Division or remainder by zero.");
            result = finite(op == '*' ? result * right : op == '/' ? result / right : std::fmod(result, right));
        }
    }

    double unary(int depth) {
        if (depth > 64) throw error("Arithmetic expressions cannot nest more than 64 levels.");
        skipWhitespace();
        char token = current();
        if (token == '+' || token == '-') {
            ++position_;
            double value = unary(depth + 1);
            return readVariable_ && token == '-' ? -value : value;
        }
        if (token == '(') {
            ++position_;
            double value = additive(depth + 1);
            skipWhitespace();
            if (current() != ')') throw error("Expected ')' in arithmetic expression.");
            ++position_;
            return value;
        }
        if (digit(token) || token == '.') return number();
        if (identifierStart(token)) {
            std::size_t start = position_++;
            while (identifierStart(current()) || digit(current())) ++position_;
            std::string name = source_.substr(start, position_ - start);
            skipWhitespace();
            if (current() == '(') {
                ++position_;
                skipWhitespace();
                std::vector<double> arguments;
                if (current() != ')') {
                    for (;;) {
                        if (arguments.size() == 64) throw error("Math calls accept at most 64 arguments.");
                        arguments.push_back(additive(depth + 1));
                        skipWhitespace();
                        if (current() != ',') break;
                        ++position_;
                    }
                }
                if (current() != ')') throw error("Expected ')' after math arguments.");
                ++position_;
                return mathFunction(name, arguments, line_, static_cast<bool>(readVariable_));
            }
            return readVariable_ ? numeric(readVariable_(name), line_, "Variable '" + name + "' must contain a finite number.") : 0;
        }
        throw error("Expected a number, variable, or '(' in arithmetic expression.");
    }

    double number() {
        std::size_t start = position_;
        bool digits = false;
        while (digit(current())) { digits = true; ++position_; }
        if (current() == '.') {
            ++position_;
            while (digit(current())) { digits = true; ++position_; }
        }
        if (!digits) throw error("Expected digits in arithmetic number.");
        if (current() == 'e' || current() == 'E') {
            ++position_;
            if (current() == '+' || current() == '-') ++position_;
            std::size_t exponent = position_;
            while (digit(current())) ++position_;
            if (position_ == exponent) throw error("Expected digits in arithmetic exponent.");
        }
        return readVariable_ ? numeric(source_.substr(start, position_ - start), line_, "Number is outside the finite numeric range.") : 0;
    }

public:
    ArithmeticParser(const std::string& source, int line, const std::function<std::string(const std::string&)>& readVariable)
        : source_(source), line_(line), readVariable_(readVariable) {}

    double parse() {
        double result = additive(0);
        skipWhitespace();
        if (position_ != source_.size()) throw error(std::string("Unexpected '") + source_[position_] + "' in arithmetic expression.");
        return result;
    }
};

struct Token { std::string value; bool quoted = false; bool formatted = false; };

std::vector<Token> tokenize(std::string_view line, int lineNumber) {
    std::vector<Token> result;
    for (std::size_t i = 0; i < line.size();) {
        if (whitespace(line[i])) { ++i; continue; }
        if (line[i] == '#') break;
        bool formatted = line.substr(i, 2) == "f\"";
        if (formatted || line[i] == '"') {
            if (formatted) ++i;
            std::string value;
            ++i;
            bool closed = false;
            while (i < line.size()) {
                char c = line[i++];
                if (c == '"') { closed = true; break; }
                if (c == '\\') {
                    if (i == line.size()) throw Error(lineNumber, "Incomplete escape sequence.");
                    switch (line[i++]) {
                        case 'n': c = '\n'; break;
                        case 't': c = '\t'; break;
                        case '"': c = '"'; break;
                        case '\\': c = '\\'; break;
                        default: throw Error(lineNumber, "Unknown escape sequence.");
                    }
                }
                value += c;
            }
            if (!closed) throw Error(lineNumber, "Unclosed string.");
            if (i < line.size() && !whitespace(line[i]) && line[i] != '#') throw Error(lineNumber, "Expected whitespace after a string.");
            if (formatted) interpolate(value, true, lineNumber, {});
            result.push_back({std::move(value), true, formatted});
        } else {
            std::size_t start = i;
            while (i < line.size() && !whitespace(line[i]) && line[i] != '#') ++i;
            result.push_back({std::string(line.substr(start, i - start)), false});
        }
    }
    return result;
}

std::optional<std::string> commandCall(std::string_view line, int lineNumber) {
    static const std::unordered_set<std::string> commands = {
        "hotkey", "send", "key", "keydown", "keyup", "sleep", "print", "click", "move", "clipboard", "run", "exit", "include",
        "winfind", "winactive", "winactivate", "winwait", "winwaitactive", "winwaitclose",
        "mousedown", "mouseup", "scroll", "scrollx", "moverel", "mousepos", "drag",
        "keystate", "mousestate", "keywait", "mousewait", "clipread", "clipwait",
        "argcount", "arg", "scriptpath", "scriptdir", "workdir", "setworkdir", "envget", "envexists", "envset", "envdelete", "throw", "settimer"
    };
    auto start = line.find_first_not_of(" \t\r");
    if (start == std::string_view::npos || !identifierStart(line[start])) return std::nullopt;
    auto open = start + 1;
    while (open < line.size() && (identifierStart(line[open]) || digit(line[open]))) ++open;
    auto name = lower(std::string(line.substr(start, open - start)));
    if (open == line.size() || line[open] != '(' || (!commands.contains(name) && !findTextCommand(name)))
        return std::nullopt;
    std::string result(line.substr(0, open));
    result += ' ';
    bool quoted = false;
    bool escaped = false;
    std::size_t argumentStart = open + 1;
    bool hasArgument = false;
    for (auto i = open + 1; i < line.size(); ++i) {
        char c = line[i];
        if (quoted) {
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == '"') quoted = false;
        } else if (c == '"') quoted = true;
        else if (c == '(') throw Error(lineNumber, "Nested command calls are not supported.");
        else if (c == '#') throw Error(lineNumber, "Close the command call before a comment.");
        else if (c == ')' || c == ',') {
            auto argument = line.substr(argumentStart, i - argumentStart);
            auto values = tokenize(argument, lineNumber);
            if (values.empty()) {
                if (c == ',' || hasArgument) throw Error(lineNumber, "Empty command argument.");
            } else {
                if (values.size() != 1) throw Error(lineNumber, "Separate command arguments with commas.");
                result += argument;
                result += ' ';
                hasArgument = true;
            }
            argumentStart = i + 1;
            if (c == ')') {
                auto tail = tokenize(line.substr(i + 1), lineNumber);
                if (!tail.empty()) {
                    if (tail.size() != 1 || tail[0].quoted || tail[0].value != "{")
                        throw Error(lineNumber, "Unexpected text after command call.");
                    result += '{';
                }
                return result;
            }
        }
    }
    throw Error(lineNumber, "Command call is missing ')'.");
}

std::optional<std::pair<std::string, std::string>> conditionHeader(std::string_view raw, int line) {
    auto first = raw.find_first_not_of(" \t\r\v\f");
    if (first == std::string_view::npos) return std::nullopt;
    auto endWord = first;
    while (endWord < raw.size() && !whitespace(raw[endWord])) ++endWord;
    auto command = lower(std::string(raw.substr(first, endWord - first)));
    if (command != "if" && command != "while") return std::nullopt;
    bool quoted = false, escaped = false;
    for (std::size_t i = endWord; i < raw.size(); ++i) {
        if (quoted) {
            if (escaped) escaped = false;
            else if (raw[i] == '\\') escaped = true;
            else if (raw[i] == '"') quoted = false;
        } else if (raw[i] == '"') quoted = true;
        else if (raw[i] == '#') { raw = raw.substr(0, i); break; }
    }
    if (quoted) throw Error(line, "Unclosed string in condition.");
    while (!raw.empty() && whitespace(raw.back())) raw.remove_suffix(1);
    if (raw.empty() || raw.back() != '{') throw Error(line, "Expected '{' after condition.");
    auto expression = std::string(raw.substr(endWord, raw.size() - endWord - 1));
    (void)condition(expression, line, {}, {});
    return std::pair{std::move(command), std::move(expression)};
}

void validateCalls(const std::vector<Statement>& statements, const std::unordered_map<std::string, const Statement*>& functions) {
    for (const auto& statement : statements) {
        if (statement.command == "call") {
            auto function = functions.find(lower(statement.arguments[0]));
            if (function == functions.end()) throw Error(statement.line, "Unknown function.", statement.source);
            if (statement.arguments.size() != function->second->arguments.size()) throw Error(statement.line, "Wrong number of function arguments.", statement.source);
        } else if (statement.command == "settimer" && statement.argumentKinds[0] == ArgumentKind::literal && statement.arguments[0].find("${") == std::string::npos) {
            auto function = functions.find(lower(statement.arguments[0]));
            if (function == functions.end() || function->second->arguments.size() != 1)
                throw Error(statement.line, "Timer callback must name a function with no parameters.", statement.source);
        }
        validateCalls(statement.body, functions);
        validateCalls(statement.otherwise, functions);
        validateCalls(statement.finalizer, functions);
    }
}

void validateBlocks(const std::vector<Statement>& statements) {
    for (const auto& statement : statements) {
        if (statement.command == "try" && statement.errorName.empty() && !statement.hasFinally)
            throw Error(statement.line, "'try' requires a following catch or finally block.");
        validateBlocks(statement.body);
        validateBlocks(statement.otherwise);
        validateBlocks(statement.finalizer);
    }
}

}

std::string lower(std::string value) {
    for (char& c : value) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return value;
}

bool isName(const std::string& value) {
    return !value.empty() && identifierStart(value[0]) &&
        std::all_of(value.begin() + 1, value.end(), [](char c) { return identifierStart(c) || digit(c); });
}

bool isVariableName(const std::string& value) {
    auto name = lower(value);
    return isName(value) && name != "true" && name != "false" && name != "and" && name != "or" && name != "not" && name != "clipboard";
}

ArgumentKind argumentKind(const std::string& value, bool quoted, bool formatted) {
    if (formatted) return ArgumentKind::formatted;
    auto name = lower(value);
    return !quoted && isName(value) && name != "true" && name != "false" ? ArgumentKind::variable : ArgumentKind::literal;
}

std::string interpolate(const std::string& value, bool formatted, int line,
    const std::function<std::string(const std::string&)>& readVariable) {
    std::string result;
    for (size_t i = 0; i < value.size();) {
        if (formatted && (value[i] == '{' || value[i] == '}')) {
            char brace = value[i];
            if (i + 1 < value.size() && value[i + 1] == brace) { result += brace; i += 2; continue; }
            auto end = value.find('}', i + 1);
            if (brace == '}' || end == std::string::npos || !isVariableName(value.substr(i + 1, end - i - 1)))
                throw Error(line, "Formatted strings require {variable}; use {{ and }} for literal braces.");
            if (readVariable) result += readVariable(value.substr(i + 1, end - i - 1));
            i = end + 1;
        } else if (!formatted && value.compare(i, 2, "${") == 0) {
            auto end = value.find('}', i + 2);
            if (end != std::string::npos && isName(value.substr(i + 2, end - i - 2))) {
                if (readVariable) result += readVariable(value.substr(i + 2, end - i - 2));
                i = end + 1;
            } else result += value[i++];
        } else result += value[i++];
    }
    return result;
}

double numeric(const std::string& value, int line, const std::string& error) {
    std::string_view text(value);
    while (!text.empty() && whitespace(text.front())) text.remove_prefix(1);
    while (!text.empty() && whitespace(text.back())) text.remove_suffix(1);
    if (!text.empty() && text.front() == '+') {
        text.remove_prefix(1);
        if (text.empty() || text.front() == '+' || text.front() == '-') throw Error(line, error);
    }
    double result = 0;
    auto conversion = std::from_chars(text.data(), text.data() + text.size(), result, std::chars_format::general);
    if (conversion.ec == std::errc::result_out_of_range && conversion.ptr == text.data() + text.size()) {
        // from_chars conflates overflow and underflow; preserve finite underflow to zero.
        std::string input(text);
        auto locale = _create_locale(LC_NUMERIC, "C");
        if (!locale) throw Error(line, "Cannot initialize numeric conversion.");
        char* end = nullptr;
        result = _strtod_l(input.c_str(), &end, locale);
        _free_locale(locale);
        if (end == input.c_str() + input.size() && std::isfinite(result)) return result;
    }
    if (text.empty() || conversion.ec != std::errc{} || conversion.ptr != text.data() + text.size() || !std::isfinite(result))
        throw Error(line, error);
    return result;
}

std::string arithmetic(const std::string& expression, int line, const std::function<std::string(const std::string&)>& readVariable) {
    return formatNumber(ArithmeticParser(expression, line, readVariable).parse(), line);
}

int integer(std::string text, int line, int minimum, int maximum) {
    auto first = text.find_first_not_of(" \t\r\n\v\f");
    auto last = text.find_last_not_of(" \t\r\n\v\f");
    if (first != std::string::npos) text = text.substr(first, last - first + 1);
    if (text.size() > 1 && text[0] == '+' && text[1] >= '0' && text[1] <= '9') text.erase(0, 1);
    int value = 0;
    auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    if (result.ec != std::errc{} || result.ptr != text.data() + text.size() || value < minimum || value > maximum)
        throw Error(line, "Expected an integer from " + std::to_string(minimum) + " to " + std::to_string(maximum) + ".");
    return value;
}

double mathFunction(const std::string& name, const std::vector<double>& args, int line, bool evaluate) {
    static const std::unordered_set<std::string> unary = {
        "abs", "ceil", "floor", "trunc", "sqrt", "sin", "cos", "tan", "asin", "acos", "atan", "exp", "log", "log10"
    };
    const auto command = lower(name);
    size_t minimum = 1, maximum = 1;
    if (command == "round") maximum = 2;
    else if (command == "pow") minimum = maximum = 2;
    else if (command == "min" || command == "max") { minimum = 2; maximum = 64; }
    else if (!unary.contains(command)) throw Error(line, "Unknown math function '" + name + "'.");
    if (args.size() < minimum || args.size() > maximum) throw Error(line, "Invalid argument count for math function '" + name + "'.");
    if (!evaluate) return 0;
    for (double value : args) if (!std::isfinite(value)) throw Error(line, "Math arguments must be finite numbers.");
    double result = 0, value = args[0];
    if (command == "abs") result = std::abs(value);
    else if (command == "ceil") result = std::ceil(value);
    else if (command == "floor") result = std::floor(value);
    else if (command == "trunc") result = std::trunc(value);
    else if (command == "sqrt") result = std::sqrt(value);
    else if (command == "pow") result = std::pow(value, args[1]);
    else if (command == "min") result = *std::min_element(args.begin(), args.end());
    else if (command == "max") result = *std::max_element(args.begin(), args.end());
    else if (command == "sin") result = std::sin(value);
    else if (command == "cos") result = std::cos(value);
    else if (command == "tan") result = std::tan(value);
    else if (command == "asin") result = std::asin(value);
    else if (command == "acos") result = std::acos(value);
    else if (command == "atan") result = std::atan(value);
    else if (command == "exp") result = std::exp(value);
    else if (command == "log") result = std::log(value);
    else if (command == "log10") result = std::log10(value);
    else if (command == "round") {
        double digits = args.size() == 2 ? args[1] : 0;
        if (digits != std::trunc(digits) || digits < -15 || digits > 15)
            throw Error(line, "Rounding digits must be an integer from -15 to 15.");
        double factor = std::pow(10.0, digits), scaled = value * factor;
        // At this magnitude a finite double has no fractional digits left to round.
        result = std::isfinite(scaled) ? std::round(scaled) / factor : value;
    }
    if (!std::isfinite(result)) throw Error(line, "Math function '" + name + "' has invalid inputs or a result outside the finite numeric range.");
    return result == 0 ? 0 : result;
}

std::string formatNumber(double result, int line) {
    if (!std::isfinite(result)) throw Error(line, "Arithmetic result is outside the finite numeric range.");
    char buffer[128];
    double magnitude = std::abs(result);
    auto format = magnitude == 0 || (magnitude >= 1e-4 && magnitude < 1e17) ? std::chars_format::fixed : std::chars_format::scientific;
    auto converted = std::to_chars(buffer, buffer + sizeof(buffer), result, format);
    if (converted.ec != std::errc{}) throw Error(line, "Could not format arithmetic result.");
    std::string text(buffer, converted.ptr);
    std::replace(text.begin(), text.end(), 'e', 'E');
    return text;
}

std::vector<Statement> parse(const std::string& source, bool checkFunctions) {
    static const std::unordered_map<std::string, std::size_t> arity = {
        {"let", 2}, {"send", 1}, {"sleep", 1}, {"print", 1}, {"click", 0}, {"move", 2}, {"clipboard", 1}, {"run", 1},
        {"repeat", 1}, {"if", 3}, {"while", 3}, {"else", 0}, {"hotkey", 1}, {"exit", 0}, {"return", 0},
        {"break", 0}, {"continue", 0}, {"key", 1}, {"keydown", 1}, {"keyup", 1}, {"include", 1},
        {"winfind", 2}, {"winactive", 2}, {"winactivate", 2}, {"winwait", 2}, {"winwaitactive", 2}, {"winwaitclose", 2},
        {"mousedown", 1}, {"mouseup", 1}, {"scroll", 1}, {"scrollx", 1}, {"moverel", 2}, {"mousepos", 2},
        {"keystate", 2}, {"mousestate", 2}, {"keywait", 3}, {"mousewait", 3}, {"clipread", 1}, {"clipwait", 1},
        {"argcount", 1}, {"arg", 2}, {"scriptpath", 1}, {"scriptdir", 1}, {"workdir", 1}, {"setworkdir", 1},
        {"envget", 2}, {"envexists", 2}, {"envset", 2}, {"envdelete", 1},
        {"try", 0}, {"catch", 1}, {"finally", 0}, {"throw", 1}, {"settimer", 2}
    };
    std::vector<Statement> root;
    std::vector<Statement> frames;
    std::size_t position = source.starts_with("\xEF\xBB\xBF") ? 3 : 0;
    int line = 0;
    while (position < source.size()) {
        ++line;
        std::size_t end = source.find('\n', position);
        if (end == std::string::npos) end = source.size();
        auto raw = std::string_view(source).substr(position, end - position);
        auto header = conditionHeader(raw, line);
        auto call = header ? std::nullopt : commandCall(raw, line);
        auto tokens = header ? std::vector<Token>{{header->first}, {"{"}} : tokenize(call ? std::string_view(*call) : raw, line);
        position = end == source.size() ? end : end + 1;
        if (tokens.empty()) continue;
        if (tokens.size() == 1 && tokens[0].value == "}" && !tokens[0].quoted) {
            if (frames.empty()) throw Error(line, "Unexpected closing brace.");
            Statement complete = std::move(frames.back());
            frames.pop_back();
            auto& current = frames.empty() ? root : frames.back().body;
            if (complete.command == "else") {
                current.back().otherwise = std::move(complete.body);
                current.back().hasOtherwise = true;
            } else if (complete.command == "catch") {
                current.back().otherwise = std::move(complete.body);
                current.back().errorName = std::move(complete.arguments[0]);
            } else if (complete.command == "finally") {
                current.back().finalizer = std::move(complete.body);
                current.back().hasFinally = true;
            } else current.push_back(std::move(complete));
            continue;
        }
        bool opens = tokens.back().value == "{" && !tokens.back().quoted;
        if (opens) tokens.pop_back();
        if (tokens.empty()) throw Error(line, "Expected a block command before '{'.");
        if (tokens[0].quoted) throw Error(line, "Command names cannot be quoted.");
        Statement statement;
        statement.command = lower(tokens[0].value);
        statement.line = line;
        if (header) statement.expression = std::move(header->second);
        if (statement.command == "call") {
            for (std::size_t i = 1; i < tokens.size(); ++i) {
                if (tokens[i].value != "->" || tokens[i].quoted) continue;
                if (i < 2 || i + 2 != tokens.size() || tokens[i + 1].quoted || !isVariableName(tokens[i + 1].value))
                    throw Error(line, "Use 'call name arguments -> variable' to capture a result.");
                statement.destination = tokens[i + 1].value;
                tokens.resize(i);
                break;
            }
        }
        for (std::size_t i = 1; i < tokens.size(); ++i) {
            statement.arguments.push_back(tokens[i].value);
            statement.argumentKinds.push_back(argumentKind(tokens[i].value, tokens[i].quoted, tokens[i].formatted));
        }
        const auto& command = statement.command;
        auto& arguments = statement.arguments;
        if (command == "function" || command == "call") {
            if (arguments.empty()) throw Error(line, "'" + command + "' expects a function name.");
        } else if (command == "return") {
            if (arguments.size() > 1) throw Error(line, "'return' expects zero or one value.");
        } else if (command == "click") {
            if (arguments.size() > 1) throw Error(line, "'click' expects zero or one mouse button.");
        } else if (command == "drag") {
            if (arguments.size() != 3 && arguments.size() != 4) throw Error(line, "Use 'drag x y milliseconds [button]'.");
        } else if (const auto* text = findTextCommand(command)) {
            if (arguments.size() < text->minimum || arguments.size() > text->maximum)
                throw Error(line, "'" + command + "' expects " + std::to_string(text->minimum) +
                    (text->minimum == text->maximum ? "" : " to " + std::to_string(text->maximum)) + " argument(s).");
            if (tokens[1].quoted || !isVariableName(arguments[0])) throw Error(line, "Text destination must be a variable name.");
        } else if (command == "calc") {
            if (arguments.size() < 2) throw Error(line, "'calc' expects a name and expression.");
            for (size_t i = 2; i < tokens.size(); ++i)
                if (tokens[i].formatted) throw Error(line, "Use bare variables in arithmetic, not formatted strings.");
            std::string expression = arguments[1];
            for (std::size_t i = 2; i < arguments.size(); ++i) { expression += ' '; expression += arguments[i]; }
            arguments.resize(2);
            statement.argumentKinds.resize(2);
            arguments[1] = std::move(expression);
            arithmetic(arguments[1], line, {});
        } else {
            auto found = arity.find(command);
            if (found == arity.end()) throw Error(line, "Unknown command '" + command + "'.");
            bool expressionCondition = (command == "if" || command == "while") && !statement.expression.empty();
            if (!expressionCondition && arguments.size() != found->second) throw Error(line, "'" + command + "' expects " + std::to_string(found->second) + " argument(s).");
        }
        bool block = command == "repeat" || command == "if" || command == "while" || command == "else" || command == "hotkey" || command == "function" ||
            command == "try" || command == "catch" || command == "finally";
        if (block != opens) throw Error(line, block ? "Expected '{'." : "Unexpected '{'.");
        if ((command == "let" || command == "calc") && (tokens[1].quoted || !isVariableName(arguments[0])))
            throw Error(line, "Expected a variable name (reserved words cannot be assigned).");
        if ((command == "function" || command == "call") && (tokens[1].quoted || !isName(arguments[0])))
            throw Error(line, "Invalid variable or function name.");
        if ((command == "hotkey" || command == "function" || command == "include") && !frames.empty()) throw Error(line, "'" + command + "' must be at the top level.");
        if (command == "include" && (tokens[1].formatted || arguments[0].empty() || arguments[0].find('\0') != std::string::npos || arguments[0].find("${") != std::string::npos))
            throw Error(line, "'include' expects a nonempty literal path without variable substitution or NUL.");
        if (command == "function") {
            std::unordered_set<std::string> parameters;
            for (std::size_t i = 1; i < arguments.size(); ++i)
                if (tokens[i + 1].quoted || !isVariableName(arguments[i]) || !parameters.insert(lower(arguments[i])).second) throw Error(line, "Function parameters must be unique, non-reserved names.");
        }
        auto& current = frames.empty() ? root : frames.back().body;
        if (command == "else" && (current.empty() || current.back().command != "if" || current.back().hasOtherwise))
            throw Error(line, "'else' must follow an if block.");
        if (command == "catch" || command == "finally") {
            if (current.empty() || current.back().command != "try" || current.back().hasFinally ||
                (command == "catch" && !current.back().errorName.empty()))
                throw Error(line, "'" + command + "' must follow a try block, with catch before finally.");
            if (command == "catch" && (tokens[1].quoted || !isVariableName(arguments[0])))
                throw Error(line, "Catch destination must be a variable name.");
        }
        if (command == "return" && std::none_of(frames.begin(), frames.end(), [](const Statement& frame) { return frame.command == "function"; }))
            throw Error(line, "'return' is only valid inside a function.");
        if (command == "return" && std::any_of(frames.begin(), frames.end(), [](const Statement& frame) { return frame.command == "finally"; }))
            throw Error(line, "'return' cannot leave a finally block.");
        if (command == "break" || command == "continue") {
            bool loop = false;
            for (auto frame = frames.rbegin(); frame != frames.rend() && frame->command != "function" && frame->command != "finally"; ++frame)
                if (frame->command == "repeat" || frame->command == "while") { loop = true; break; }
            if (!loop) throw Error(line, "'" + command + "' is only valid inside a loop.");
        }
        auto literal = [&](size_t i) { return statement.argumentKinds[i] == ArgumentKind::literal && arguments[i].find("${") == std::string::npos; };
        if (command == "hotkey") {
            if (tokens[1].formatted || arguments[0].find("${") != std::string::npos) throw Error(line, "Hotkeys require a literal chord.");
            parseChord(arguments[0], line);
        }
        if (command == "key" && literal(0)) parseChord(arguments[0], line);
        if ((command == "keydown" || command == "keyup") && literal(0)) parseKey(arguments[0], line);
        if ((command == "mousedown" || command == "mouseup" || (command == "click" && !arguments.empty())) && literal(0))
            parseMouseButton(arguments[0], line);
        if (command == "drag" && arguments.size() == 4 && literal(3)) parseMouseButton(arguments[3], line);
        if (command == "keystate" && literal(1)) parseKey(arguments[1], line);
        if (command == "mousestate" && literal(1)) parseMouseButton(arguments[1], line);
        if (command == "keywait" || command == "mousewait") {
            if (literal(0)) {
                if (command == "keywait") parseKey(arguments[0], line);
                else parseMouseButton(arguments[0], line);
            }
            if (literal(1)) parseDownState(arguments[1], line);
        }
        if (command == "keystate" || command == "mousestate" || command == "clipread" ||
            command == "argcount" || command == "arg" || command == "scriptpath" || command == "scriptdir" ||
            command == "workdir" || command == "envget" || command == "envexists") {
            if (tokens[1].quoted || !isVariableName(arguments[0])) throw Error(line, "Query destination must be a variable name.");
        }
        if (command == "mousepos") {
            if (tokens[1].quoted || tokens[2].quoted || !isVariableName(arguments[0]) || !isVariableName(arguments[1]) || lower(arguments[0]) == lower(arguments[1]))
                throw Error(line, "Mouse position requires two distinct variable names.");
        }
        if (command == "winfind" || command == "winactive") {
            if (tokens[1].quoted || !isVariableName(arguments[0])) throw Error(line, "Window query destination must be a variable name.");
            if (literal(1)) parseWindowTarget(arguments[1], line);
        } else if (command == "winactivate" || command == "winwait" || command == "winwaitactive" || command == "winwaitclose") {
            if (literal(0)) parseWindowTarget(arguments[0], line);
        }
        if (opens) {
            if (frames.size() >= 64) throw Error(line, "Blocks cannot nest more than 64 levels.");
            frames.push_back(std::move(statement));
        } else current.push_back(std::move(statement));
    }
    if (!frames.empty()) throw Error(frames.back().line, "Block is missing a closing brace.");
    validateBlocks(root);
    if (checkFunctions) validateFunctions(root);
    return root;
}

void validateFunctions(const std::vector<Statement>& statements) {
    std::unordered_map<std::string, const Statement*> functions;
    for (const auto& statement : statements)
        if (statement.command == "function" && !functions.emplace(lower(statement.arguments[0]), &statement).second)
            throw Error(statement.line, "Duplicate function name.", statement.source);
    validateCalls(statements, functions);
}

}
