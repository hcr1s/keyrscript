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

std::optional<std::string> commandCall(std::string_view line, int lineNumber) {
    static const std::unordered_set<std::string> commands = {
        "hotkey", "send", "key", "keydown", "keyup", "sleep", "print", "click", "move", "clipboard", "run", "exit", "include"
    };
    auto start = line.find_first_not_of(" \t\r");
    if (start == std::string_view::npos || !identifierStart(line[start])) return std::nullopt;
    auto open = start + 1;
    while (open < line.size() && (identifierStart(line[open]) || digit(line[open]))) ++open;
    if (open == line.size() || line[open] != '(' || !commands.contains(lower(std::string(line.substr(start, open - start)))))
        return std::nullopt;
    std::string result(line.substr(0, open));
    result += ' ';
    bool quoted = false;
    bool escaped = false;
    for (auto i = open + 1; i < line.size(); ++i) {
        char c = line[i];
        if (quoted) {
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == '"') quoted = false;
        } else if (c == '"') quoted = true;
        else if (c == '(') throw Error(lineNumber, "Nested command calls are not supported.");
        else if (c == ')') {
            result += ' ';
            result += line.substr(i + 1);
            return result;
        } else if (c == ',') c = ' ';
        result += c;
    }
    throw Error(lineNumber, "Command call is missing ')'.");
}

struct ConditionToken { std::string value; bool quoted = false; };

class ConditionParser {
    std::vector<ConditionToken> tokens_;
    std::size_t position_ = 0;
    int line_;
    const std::function<std::string(const std::string&)>& expand_;
    const std::function<std::string()>& clipboard_;
    bool evaluate_;

    [[noreturn]] void fail(const std::string& message) const { throw Error(line_, message); }
    bool is(const char* value) const {
        return position_ < tokens_.size() && !tokens_[position_].quoted && lower(tokens_[position_].value) == value;
    }
    bool take(const char* value) {
        if (!is(value)) return false;
        ++position_;
        return true;
    }
    std::string operand() {
        if (position_ == tokens_.size() || is("and") || is("or") || is("not") || is(")") || is("("))
            fail("Expected a comparison value.");
        std::string source;
        std::size_t count = 0;
        bool arithmeticExpression = false;
        while (position_ < tokens_.size() && !is("and") && !is("or") && !is("not") && !is(")") &&
               tokens_[position_].value != "==" && tokens_[position_].value != "!=" &&
               tokens_[position_].value != "<" && tokens_[position_].value != "<=" &&
               tokens_[position_].value != ">" && tokens_[position_].value != ">=") {
            const auto& token = tokens_[position_++];
            if (count++) source += ' ';
            if (token.quoted) {
                if (count != 1) fail("String values cannot be used in arithmetic.");
            }
            source += token.value;
            bool numericPrefix = !token.value.empty() && (digit(token.value[0]) || token.value[0] == '.' ||
                (token.value[0] == '-' && token.value.size() > 1 && digit(token.value[1])) || token.value.starts_with("${"));
            if (!token.quoted && numericPrefix && token.value.find_first_of("+-*/%") != std::string::npos)
                arithmeticExpression = true;
        }
        if (!count) fail("Expected a comparison value.");
        if (count > 1) arithmeticExpression = true;
        if (!arithmeticExpression) return evaluate_ ? expand_(source) : std::string{};

        for (std::size_t start = 0; (start = source.find("${", start)) != std::string::npos;) {
            auto end = source.find('}', start + 2);
            if (end == std::string::npos || !isName(source.substr(start + 2, end - start - 2)))
                fail("Invalid variable in arithmetic condition.");
            auto name = source.substr(start + 2, end - start - 2);
            source.replace(start, end - start + 1, name);
            start += name.size();
        }
        if (!evaluate_) { (void)arithmetic(source, line_, {}); return {}; }
        return arithmetic(source, line_, [&](const auto& name) { return expand_("${" + name + "}"); });
    }
    bool comparison() {
        auto left = operand();
        if (position_ == tokens_.size()) fail("Expected a comparison operator.");
        auto op = tokens_[position_++].value;
        if (op != "==" && op != "!=" && op != "<" && op != "<=" && op != ">" && op != ">=")
            fail("Use ==, !=, <, <=, > or >= in conditions.");
        auto right = operand();
        if (!evaluate_) return false;
        if (lower(left) == "clipboard") left = clipboard_();
        if (op == "==" || op == "!=") return (left == right) == (op == "==");
        double a = numeric(left, line_, "Ordered comparisons require finite numbers.");
        double b = numeric(right, line_, "Ordered comparisons require finite numbers.");
        if (op == "<") return a < b;
        if (op == "<=") return a <= b;
        if (op == ">") return a > b;
        return a >= b;
    }
    bool primary(bool evaluate) {
        bool prior = evaluate_;
        evaluate_ = evaluate;
        bool result;
        if (take("not")) result = !primary(evaluate);
        else if (take("(")) {
            result = disjunction(evaluate);
            if (!take(")")) fail("Expected ')' in condition.");
        } else result = comparison();
        evaluate_ = prior;
        return result;
    }
    bool conjunction(bool evaluate) {
        bool result = primary(evaluate);
        while (take("and")) {
            bool right = primary(evaluate && result);
            result = result && right;
        }
        return result;
    }
    bool disjunction(bool evaluate) {
        bool result = conjunction(evaluate);
        while (take("or")) {
            bool right = conjunction(evaluate && !result);
            result = result || right;
        }
        return result;
    }

public:
    ConditionParser(const std::string& source, int line,
        const std::function<std::string(const std::string&)>& expand,
        const std::function<std::string()>& clipboard)
        : line_(line), expand_(expand), clipboard_(clipboard), evaluate_(static_cast<bool>(expand)) {
        for (std::size_t i = 0; i < source.size();) {
            if (whitespace(source[i])) { ++i; continue; }
            if (source[i] == '(' || source[i] == ')') { tokens_.push_back({source.substr(i++, 1)}); continue; }
            if (i + 1 < source.size() && (source.substr(i, 2) == "==" || source.substr(i, 2) == "!=" ||
                source.substr(i, 2) == "<=" || source.substr(i, 2) == ">=")) {
                tokens_.push_back({source.substr(i, 2)});
                i += 2;
                continue;
            }
            if (source[i] == '<' || source[i] == '>') { tokens_.push_back({source.substr(i++, 1)}); continue; }
            if (source[i] == '"') {
                std::string value;
                ++i;
                bool closed = false;
                while (i < source.size()) {
                    char c = source[i++];
                    if (c == '"') { closed = true; break; }
                    if (c == '\\') {
                        if (i == source.size()) fail("Incomplete escape sequence in condition.");
                        switch (source[i++]) {
                            case 'n': c = '\n'; break;
                            case 't': c = '\t'; break;
                            case '"': c = '"'; break;
                            case '\\': c = '\\'; break;
                            default: fail("Unknown escape sequence in condition.");
                        }
                    }
                    value += c;
                }
                if (!closed) fail("Unclosed string in condition.");
                tokens_.push_back({std::move(value), true});
                continue;
            }
            auto start = i;
            while (i < source.size() && !whitespace(source[i]) && source[i] != '(' && source[i] != ')' &&
                   source[i] != '<' && source[i] != '>' && source[i] != '=' && source[i] != '!') ++i;
            if (start == i) fail("Unexpected character in condition.");
            tokens_.push_back({source.substr(start, i - start)});
        }
    }

    bool parse() {
        bool result = disjunction(evaluate_);
        if (position_ != tokens_.size()) fail("Unexpected token in condition.");
        return result;
    }
};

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

bool condition(const std::string& expression, int line,
    const std::function<std::string(const std::string&)>& expand,
    const std::function<std::string()>& readClipboard) {
    return ConditionParser(expression, line, expand, readClipboard).parse();
}

std::vector<Statement> parse(const std::string& source, bool checkFunctions) {
    static const std::unordered_map<std::string, std::size_t> arity = {
        {"let", 2}, {"send", 1}, {"sleep", 1}, {"print", 1}, {"click", 0}, {"move", 2}, {"clipboard", 1}, {"run", 1},
        {"repeat", 1}, {"if", 3}, {"while", 3}, {"else", 0}, {"hotkey", 1}, {"exit", 0}, {"return", 0},
        {"break", 0}, {"continue", 0}, {"key", 1}, {"keydown", 1}, {"keyup", 1}, {"include", 1}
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
        auto call = commandCall(raw, line);
        auto tokens = tokenize(call ? std::string_view(*call) : raw, line);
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
            } else current.push_back(std::move(complete));
            continue;
        }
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
        for (std::size_t i = 1; i < tokens.size(); ++i) statement.arguments.push_back(tokens[i].value);
        const auto& command = statement.command;
        auto& arguments = statement.arguments;
        if ((command == "if" || command == "while") && arguments.size() > 3) {
            for (std::size_t i = 1; i < tokens.size(); ++i) {
                if (!statement.expression.empty()) statement.expression += ' ';
                if (tokens[i].quoted) {
                    statement.expression += '"';
                    for (char c : tokens[i].value) {
                        if (c == '"' || c == '\\') statement.expression += '\\';
                        if (c == '\n') statement.expression += "\\n";
                        else if (c == '\t') statement.expression += "\\t";
                        else statement.expression += c;
                    }
                    statement.expression += '"';
                } else statement.expression += tokens[i].value;
            }
            (void)condition(statement.expression, line, {}, {});
        }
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
            bool expressionCondition = (command == "if" || command == "while") && !statement.expression.empty();
            if (!expressionCondition && arguments.size() != found->second) throw Error(line, "'" + command + "' expects " + std::to_string(found->second) + " argument(s).");
        }
        bool block = command == "repeat" || command == "if" || command == "while" || command == "else" || command == "hotkey" || command == "function";
        if (block != opens) throw Error(line, block ? "Expected '{'." : "Unexpected '{'.");
        if ((command == "if" || command == "while") && statement.expression.empty() && arguments[1] != "==" && arguments[1] != "!=" &&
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
        if (command == "key" || command == "hotkey") parseChord(arguments[0], line);
        if (command == "keydown" || command == "keyup") parseKey(arguments[0], line);
        if (opens) {
            if (frames.size() >= 64) throw Error(line, "Blocks cannot nest more than 64 levels.");
            frames.push_back(std::move(statement));
        } else current.push_back(std::move(statement));
    }
    if (!frames.empty()) throw Error(frames.back().line, "Block is missing a closing brace.");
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
