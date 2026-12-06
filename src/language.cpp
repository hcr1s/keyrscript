#include "language.hpp"
#include "desktop.hpp"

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

struct Token { std::string value; bool quoted = false; };

std::string_view trimView(std::string_view text) {
    while (!text.empty() && whitespace(text.front())) text.remove_prefix(1);
    while (!text.empty() && whitespace(text.back())) text.remove_suffix(1);
    return text;
}

std::string_view stripComment(std::string_view line, bool hashHotkey = false) {
    bool quoted = false;
    bool escaped = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (quoted) {
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == '"') quoted = false;
        } else if (c == '"') quoted = true;
        else if ((c == '#' && !(hashHotkey && i < line.find("::"))) ||
                 (c == '-' && i + 1 < line.size() && line[i + 1] == '-') ||
                 (c == ';' && (i == 0 || whitespace(line[i - 1])))) return line.substr(0, i);
    }
    return line;
}

std::vector<Token> tokenize(std::string_view line, int lineNumber) {
    std::vector<Token> result;
    for (std::size_t i = 0; i < line.size();) {
        if (whitespace(line[i])) { ++i; continue; }
        if (line[i] == '#') break;
        if (line[i] == '"') {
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
            result.push_back({std::move(value), true});
        } else {
            std::size_t start = i;
            while (i < line.size() && !whitespace(line[i]) && line[i] != '#') ++i;
            result.push_back({std::string(line.substr(start, i - start)), false});
        }
    }
    return result;
}

struct CallSyntax {
    std::string name;
    std::vector<Token> arguments;
    bool block = false;
};

std::optional<CallSyntax> callSyntax(std::string_view text, int line) {
    text = trimView(text);
    auto open = text.find('(');
    if (open == std::string_view::npos || !isName(std::string(trimView(text.substr(0, open))))) return std::nullopt;
    CallSyntax result;
    result.name = std::string(trimView(text.substr(0, open)));
    bool quoted = false;
    bool escaped = false;
    std::size_t close = std::string_view::npos;
    std::size_t start = open + 1;
    for (std::size_t i = start; i < text.size(); ++i) {
        char c = text[i];
        if (quoted) {
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == '"') quoted = false;
        } else if (c == '"') quoted = true;
        else if (c == '(') throw Error(line, "Nested calls are not supported here.");
        else if (c == ',' || c == ')') {
            auto part = trimView(text.substr(start, i - start));
            if (!part.empty()) {
                auto tokens = tokenize(part, line);
                if (tokens.size() != 1) throw Error(line, "Call arguments must be single values.");
                result.arguments.push_back(std::move(tokens[0]));
            } else if (c == ',' || !result.arguments.empty()) throw Error(line, "Empty call argument.");
            start = i + 1;
            if (c == ')') { close = i; break; }
        }
    }
    if (close == std::string_view::npos) throw Error(line, "Call is missing ')'.");
    auto tail = trimView(text.substr(close + 1));
    if (tail == "do") result.block = true;
    else if (!tail.empty()) throw Error(line, "Unexpected text after ')'.");
    return result;
}

std::string valueArgument(const Token& token, int line) {
    if (token.quoted || token.value == "true" || token.value == "false") return token.value;
    if (isName(token.value))
        return "${" + token.value + "}";
    if (token.value.starts_with("${") && token.value.ends_with('}') &&
        isName(token.value.substr(2, token.value.size() - 3))) return token.value;
    try { numeric(token.value, line, "Expected a literal or variable."); }
    catch (const Error&) { throw Error(line, "Call arguments need a literal or variable; assign expressions first."); }
    return token.value;
}

std::string ahkChord(std::string chord, int line) {
    if (chord.empty() || chord.find_first_of("^!+#") != 0) return chord;
    std::string named;
    std::size_t i = 0;
    while (i < chord.size()) {
        switch (chord[i]) {
            case '^': named += "Ctrl+"; break;
            case '!': named += "Alt+"; break;
            case '+': named += "Shift+"; break;
            case '#': named += "Win+"; break;
            default: goto done;
        }
        ++i;
    }
done:
    if (i == chord.size()) throw Error(line, "AHK hotkey is missing its key.");
    return named + chord.substr(i);
}

void validateCalls(const std::vector<Statement>& statements, const std::unordered_map<std::string, const Statement*>& functions) {
    for (const auto& statement : statements) {
        if (statement.command == "call") {
            auto function = functions.find(lower(statement.arguments[0]));
            if (function == functions.end()) throw Error(statement.line, "Unknown function.", statement.source);
            if (statement.arguments.size() != function->second->arguments.size()) throw Error(statement.line, "Wrong number of function arguments.", statement.source);
        }
        validateCalls(statement.body, functions);
        validateCalls(statement.otherwise, functions);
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
    double result = ArithmeticParser(expression, line, readVariable).parse();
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
        {"break", 0}, {"continue", 0}, {"key", 1}, {"keydown", 1}, {"keyup", 1}, {"include", 1}
    };
    std::vector<Statement> root;
    std::vector<Statement> frames;
    std::vector<bool> endBlocks;
    auto closeBlock = [&](int number, bool ending) {
        if (frames.empty()) throw Error(number, ending ? "Unexpected 'end'." : "Unexpected closing brace.");
        if (endBlocks.back() != ending) throw Error(number, ending ? "Expected '}'." : "Expected 'end'.");
        Statement complete = std::move(frames.back());
        frames.pop_back();
        endBlocks.pop_back();
        auto& current = frames.empty() ? root : frames.back().body;
        if (complete.command == "else") {
            current.back().otherwise = std::move(complete.body);
            current.back().hasOtherwise = true;
        } else current.push_back(std::move(complete));
    };
    std::size_t position = source.starts_with("\xEF\xBB\xBF") ? 3 : 0;
    int line = 0;
    while (position < source.size()) {
        ++line;
        std::size_t end = source.find('\n', position);
        if (end == std::string::npos) end = source.size();
        auto raw = std::string_view(source).substr(position, end - position);
        position = end == source.size() ? end : end + 1;
        auto trimmed = trimView(raw);
        auto possibleHotkey = trimmed.find("::");
        bool hashHotkey = possibleHotkey != std::string_view::npos &&
                          trimmed.substr(0, possibleHotkey).find_first_of(" \t\"(") == std::string_view::npos;
        auto code = trimView(stripComment(raw, hashHotkey));
        if (code.empty()) continue;
        if (code == "}" || code == "end") {
            closeBlock(line, code == "end");
            continue;
        }
        auto separator = code.find("::");
        bool ahkHotkey = separator != std::string_view::npos &&
                         code.substr(0, separator).find_first_of(" \t\"(") == std::string_view::npos;
        if (ahkHotkey && trimView(code.substr(separator + 2)) != "{") {
            if (!frames.empty()) throw Error(line, "'hotkey' must be at the top level.");
            auto action = trimView(code.substr(separator + 2));
            if (action.empty()) throw Error(line, "AHK hotkey needs an action or '{'.");
            bool quoted = false;
            bool escaped = false;
            for (std::size_t i = 0; i + 1 < action.size(); ++i) {
                if (quoted) {
                    if (escaped) escaped = false;
                    else if (action[i] == '\\') escaped = true;
                    else if (action[i] == '"') quoted = false;
                } else if (action[i] == '"') quoted = true;
                else if (action[i] == ':' && action[i + 1] == ':') throw Error(line, "Nested AHK hotkeys are not supported.");
            }
            std::vector<Statement> body;
            try { body = parse(std::string(action), false); }
            catch (const Error& error) { throw Error(line, error.detail); }
            if (body.size() != 1 || body[0].command == "function" || body[0].command == "hotkey" || body[0].command == "include")
                throw Error(line, "AHK hotkey needs one action.");
            body[0].line = line;
            Statement hotkey;
            hotkey.command = "hotkey";
            hotkey.arguments = {ahkChord(std::string(trimView(code.substr(0, separator))), line)};
            hotkey.line = line;
            parseChord(hotkey.arguments[0], line);
            hotkey.body = std::move(body);
            root.push_back(std::move(hotkey));
            continue;
        }
        std::vector<Token> tokens;
        bool opensEnd = false;
        bool luaElse = code == "else" && !frames.empty() && frames.back().command == "if" && endBlocks.back();
        if (luaElse) {
            closeBlock(line, true);
            tokens = {{"else"}, {"{"}};
            opensEnd = true;
        } else if (ahkHotkey) {
            auto name = trimView(code.substr(0, separator));
            if (name.empty()) throw Error(line, "AHK hotkey is missing its key.");
            tokens = {{"hotkey"}, {ahkChord(std::string(name), line)}, {"{"}};
        } else if (code.starts_with("function ") && callSyntax(code.substr(9), line)) {
            auto call = *callSyntax(code.substr(9), line);
            if (call.block) throw Error(line, "Function definitions end with 'end'.");
            tokens.push_back({"function"});
            tokens.push_back({std::move(call.name)});
            for (auto& argument : call.arguments) tokens.push_back(std::move(argument));
            tokens.push_back({"{"});
            opensEnd = true;
        } else if ((code.starts_with("if ") && code.ends_with(" then")) ||
                   (code.starts_with("while ") && code.ends_with(" do"))) {
            bool condition = code.starts_with("if ");
            auto inner = trimView(code.substr(condition ? 3 : 6, code.size() - (condition ? 8 : 9)));
            auto parts = tokenize(inner, line);
            if (parts.size() != 3) throw Error(line, "Use 'if left operator right then' or 'while left operator right do'.");
            tokens.push_back({condition ? "if" : "while"});
            tokens.push_back({!parts[0].quoted && lower(parts[0].value) == "clipboard" ? parts[0].value : valueArgument(parts[0], line)});
            tokens.push_back(std::move(parts[1]));
            tokens.push_back({valueArgument(parts[2], line)});
            tokens.push_back({"{"});
            opensEnd = true;
        } else if (auto call = callSyntax(code, line)) {
            auto command = lower(call->name);
            bool builtin = arity.contains(command) || command == "calc" || command == "call" || command == "function";
            tokens.push_back({builtin ? command : "call"});
            if (!builtin) tokens.push_back({std::move(call->name)});
            for (auto& argument : call->arguments) {
                bool literal = command == "key" || command == "keydown" || command == "keyup" ||
                               command == "hotkey" || command == "include";
                tokens.push_back({literal ? argument.value : valueArgument(argument, line), argument.quoted});
            }
            if (call->block) { tokens.push_back({"{"}); opensEnd = true; }
        } else {
            auto equal = code.find('=');
            auto left = equal == std::string_view::npos ? std::string_view{} : trimView(code.substr(0, equal));
            if (left.starts_with("local ")) left = trimView(left.substr(6));
            if (isName(std::string(left))) {
                auto right = trimView(code.substr(equal + 1));
                if (right.empty()) throw Error(line, "Assignment needs a value.");
                if (auto call = callSyntax(right, line)) {
                    if (call->block || arity.contains(lower(call->name))) throw Error(line, "Only named functions return values here.");
                    tokens = {{"call"}, {std::move(call->name)}};
                    for (auto& argument : call->arguments) tokens.push_back({valueArgument(argument, line), argument.quoted});
                    tokens.push_back({"->"});
                    tokens.push_back({std::string(left)});
                } else {
                    auto value = tokenize(right, line);
                    if (value.size() == 1 && (value[0].quoted || isName(value[0].value)))
                        tokens = {{"let"}, {std::string(left)}, {valueArgument(value[0], line)}};
                    else {
                        arithmetic(std::string(right), line, {});
                        tokens = {{"calc"}, {std::string(left)}, {std::string(right)}};
                    }
                }
            } else tokens = tokenize(code, line);
        }
        if (tokens.empty()) continue;
        if (tokens[0].value == "return" && tokens.size() == 2 && !tokens[1].quoted &&
            std::any_of(frames.begin(), frames.end(), [&](const Statement& frame) {
                return frame.command == "function" && endBlocks[&frame - frames.data()];
            })) tokens[1].value = valueArgument(tokens[1], line);
        bool opens = tokens.back().value == "{" && !tokens.back().quoted;
        if (opens) tokens.pop_back();
        if (tokens.empty()) throw Error(line, "Expected a block command before '{'.");
        Statement statement;
        statement.command = lower(tokens[0].value);
        statement.line = line;
        if (statement.command == "call") {
            for (std::size_t i = 1; i < tokens.size(); ++i) {
                if (tokens[i].value != "->" || tokens[i].quoted) continue;
                if (i < 2 || i + 2 != tokens.size() || !isName(tokens[i + 1].value))
                    throw Error(line, "Use 'call name arguments -> variable' to capture a result.");
                statement.destination = tokens[i + 1].value;
                tokens.resize(i);
                break;
            }
        }
        for (std::size_t i = 1; i < tokens.size(); ++i) statement.arguments.push_back(std::move(tokens[i].value));
        const auto& command = statement.command;
        auto& arguments = statement.arguments;
        if (command == "function" || command == "call") {
            if (arguments.empty()) throw Error(line, "'" + command + "' expects a function name.");
        } else if (command == "return") {
            if (arguments.size() > 1) throw Error(line, "'return' expects zero or one value.");
        } else if (command == "calc") {
            if (arguments.size() < 2) throw Error(line, "'calc' expects a name and expression.");
            std::string expression = arguments[1];
            for (std::size_t i = 2; i < arguments.size(); ++i) { expression += ' '; expression += arguments[i]; }
            arguments.resize(2);
            arguments[1] = std::move(expression);
            arithmetic(arguments[1], line, {});
        } else {
            auto found = arity.find(command);
            if (found == arity.end()) throw Error(line, "Unknown command '" + command + "'.");
            if (arguments.size() != found->second) throw Error(line, "'" + command + "' expects " + std::to_string(found->second) + " argument(s).");
        }
        bool block = command == "repeat" || command == "if" || command == "while" || command == "else" || command == "hotkey" || command == "function";
        if (block != opens) throw Error(line, block ? "Expected '{'." : "Unexpected '{'.");
        if ((command == "if" || command == "while") && arguments[1] != "==" && arguments[1] != "!=" &&
            arguments[1] != "<" && arguments[1] != "<=" && arguments[1] != ">" && arguments[1] != ">=")
            throw Error(line, "Use ==, !=, <, <=, > or >= in conditions.");
        if ((command == "let" || command == "calc" || command == "function" || command == "call") && !isName(arguments[0]))
            throw Error(line, "Invalid variable or function name.");
        if ((command == "hotkey" || command == "function" || command == "include") && !frames.empty()) throw Error(line, "'" + command + "' must be at the top level.");
        if (command == "include" && (arguments[0].empty() || arguments[0].find('\0') != std::string::npos || arguments[0].find("${") != std::string::npos))
            throw Error(line, "'include' expects a nonempty literal path without variable substitution or NUL.");
        if (command == "function") {
            std::unordered_set<std::string> parameters;
            for (std::size_t i = 1; i < arguments.size(); ++i)
                if (!isName(arguments[i]) || !parameters.insert(lower(arguments[i])).second) throw Error(line, "Function parameters must be unique names.");
        }
        auto& current = frames.empty() ? root : frames.back().body;
        if (command == "else" && (current.empty() || current.back().command != "if" || current.back().hasOtherwise))
            throw Error(line, "'else' must follow an if block.");
        if (command == "return" && std::none_of(frames.begin(), frames.end(), [](const Statement& frame) { return frame.command == "function"; }))
            throw Error(line, "'return' is only valid inside a function.");
        if (command == "break" || command == "continue") {
            bool loop = false;
            for (auto frame = frames.rbegin(); frame != frames.rend() && frame->command != "function"; ++frame)
                if (frame->command == "repeat" || frame->command == "while") { loop = true; break; }
            if (!loop) throw Error(line, "'" + command + "' is only valid inside a loop.");
        }
        if (command == "key" || command == "hotkey") {
            arguments[0] = ahkChord(arguments[0], line);
            parseChord(arguments[0], line);
        }
        if (command == "keydown" || command == "keyup") parseKey(arguments[0], line);
        if (opens) {
            if (frames.size() >= 64) throw Error(line, "Blocks cannot nest more than 64 levels.");
            frames.push_back(std::move(statement));
            endBlocks.push_back(opensEnd);
        } else current.push_back(std::move(statement));
    }
    if (!frames.empty()) throw Error(frames.back().line, endBlocks.back() ? "Block is missing 'end'." : "Block is missing a closing brace.");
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
