#include "language.hpp"
#include <cmath>
#include <string_view>

namespace senda {
namespace {
bool space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f'; }
bool digit(char c) { return c >= '0' && c <= '9'; }
enum class Kind { end, value, quoted, formatted, number, symbol };
struct Token { Kind kind; std::string text; };
struct Value { std::string text; bool clipboard = false; };

class Parser {
    std::string_view source;
    int line;
    const std::function<std::string(const std::string&, ArgumentKind)>& resolve;
    const std::function<std::string()>& clipboard;
    std::size_t position = 0;
    Token token{Kind::end, {}};

    [[noreturn]] void fail(const char* message) const { throw Error(line, message); }
    void depthCheck(int depth) const {
        if (depth > 64) fail("Conditions cannot nest more than 64 levels.");
    }
    bool delimiter(char c) const {
        return space(c) || std::string_view(",()+-*/%<>=!#").find(c) != std::string_view::npos;
    }
    void next() {
        while (position < source.size() && space(source[position])) ++position;
        if (position == source.size() || source[position] == '#') { token = {Kind::end, {}}; return; }
        char c = source[position];
        bool formatted = source.substr(position, 2) == "f\"";
        if (formatted || c == '"') {
            if (formatted) ++position;
            ++position;
            std::string text;
            bool closed = false;
            while (position < source.size()) {
                c = source[position++];
                if (c == '"') { closed = true; break; }
                if (c == '\\') {
                    if (position == source.size()) fail("Incomplete escape sequence in condition.");
                    switch (source[position++]) {
                        case 'n': c = '\n'; break;
                        case 't': c = '\t'; break;
                        case '\\': c = '\\'; break;
                        case '"': c = '"'; break;
                        default: fail("Unknown escape sequence in condition.");
                    }
                }
                text += c;
            }
            if (!closed) fail("Unclosed string in condition.");
            if (formatted) interpolate(text, true, line, {});
            token = {formatted ? Kind::formatted : Kind::quoted, std::move(text)};
            return;
        }
        if (std::string_view(",()+-*/%<>=!").find(c) != std::string_view::npos) {
            token = {Kind::symbol, std::string(1, c)};
            ++position;
            if ((c == '<' || c == '>' || c == '=' || c == '!') && position < source.size() && source[position] == '=') {
                token.text += '=';
                ++position;
            }
            return;
        }
        auto start = position;
        if (source.substr(start, 2) == "${") {
            auto end = source.find('}', start + 2);
            if (end == std::string_view::npos || !isName(std::string(source.substr(start + 2, end - start - 2))))
                fail("Invalid variable reference in condition.");
            auto after = end + 1;
            if (after == source.size() || delimiter(source[after]) || std::string_view("+-*/%").find(source[after]) != std::string_view::npos) {
                position = after;
                token = {Kind::value, std::string(source.substr(start, position - start))};
                return;
            }
        }
        if (digit(c) || (c == '.' && position + 1 < source.size() && digit(source[position + 1]))) {
            auto end = position;
            bool validExponent = true;
            while (end < source.size() && digit(source[end])) ++end;
            if (end < source.size() && source[end] == '.') {
                ++end;
                while (end < source.size() && digit(source[end])) ++end;
            }
            if (end < source.size() && (source[end] == 'e' || source[end] == 'E')) {
                ++end;
                if (end < source.size() && (source[end] == '+' || source[end] == '-')) ++end;
                auto exponent = end;
                while (end < source.size() && digit(source[end])) ++end;
                validExponent = end != exponent;
            }
            if (validExponent && (end == source.size() || delimiter(source[end]) || std::string_view("+-*/%").find(source[end]) != std::string_view::npos)) {
                position = end;
                token = {Kind::number, std::string(source.substr(start, end - start))};
                return;
            }
        }
        while (position < source.size() && !delimiter(source[position]) && source[position] != '"') ++position;
        if (position == start) fail("Unexpected character in condition.");
        token = {Kind::value, std::string(source.substr(start, position - start))};
    }
    bool is(const char* text) const {
        return token.kind != Kind::quoted && token.kind != Kind::formatted && token.kind != Kind::end && lower(token.text) == text;
    }
    bool take(const char* text) {
        if (!is(text)) return false;
        next();
        return true;
    }
    bool truth(const Value& value) const {
        if (value.text.empty() || lower(value.text) == "false") return false;
        try { return numeric(value.text, line, "") != 0; }
        catch (const Error&) { return true; }
    }
    double number(const Value& value) const {
        return numeric(value.text, line, "Arithmetic operands must contain finite numbers.");
    }
    Value boolean(bool value) const { return {value ? "true" : "false"}; }
    Value atom(bool evaluate, int depth) {
        depthCheck(depth);
        if (take("(")) {
            auto result = disjunction(evaluate, depth + 1);
            if (!take(")")) fail("Expected ')' in condition.");
            return result;
        }
        if (token.kind == Kind::end || token.kind == Kind::symbol || is("and") || is("or") || is("not"))
            fail("Expected a value in condition.");
        auto current = token;
        next();
        if (current.kind == Kind::value && isName(current.text) && take("(")) {
            std::vector<double> arguments;
            if (!is(")")) {
                for (;;) {
                    if (arguments.size() == 64) fail("Math calls accept at most 64 arguments.");
                    auto argument = sum(evaluate, depth + 1);
                    arguments.push_back(evaluate ? number(argument) : 0);
                    if (!take(",")) break;
                }
            }
            if (!take(")")) fail("Expected ')' after math arguments.");
            auto result = mathFunction(current.text, arguments, line, evaluate);
            return evaluate ? Value{formatNumber(result, line)} : Value{};
        }
        if (!evaluate) return {};
        if (current.kind == Kind::number) (void)numeric(current.text, line, "Condition number is outside the finite numeric range.");
        if (current.kind == Kind::value && lower(current.text) == "clipboard") return {"clipboard", true};
        return {resolve(current.text, argumentKind(current.text, current.kind == Kind::quoted, current.kind == Kind::formatted))};
    }
    Value unary(bool evaluate, int depth) {
        depthCheck(depth);
        if (is("+") || is("-")) {
            bool negative = take("-");
            if (!negative) take("+");
            auto result = unary(evaluate, depth + 1);
            return evaluate ? Value{formatNumber((negative ? -1 : 1) * number(result), line)} : Value{};
        }
        return atom(evaluate, depth);
    }
    Value product(bool evaluate, int depth) {
        auto result = unary(evaluate, depth);
        while (is("*") || is("/") || is("%")) {
            auto op = token.text;
            next();
            auto right = unary(evaluate, depth);
            if (evaluate) {
                auto a = number(result), b = number(right);
                if (op != "*" && b == 0) fail("Division or remainder by zero.");
                result = {formatNumber(op == "*" ? a * b : op == "/" ? a / b : std::fmod(a, b), line)};
            }
        }
        return result;
    }
    Value sum(bool evaluate, int depth) {
        auto result = product(evaluate, depth);
        while (is("+") || is("-")) {
            bool subtract = take("-");
            if (!subtract) take("+");
            auto right = product(evaluate, depth);
            if (evaluate) result = {formatNumber(number(result) + (subtract ? -1 : 1) * number(right), line)};
        }
        return result;
    }
    Value comparison(bool evaluate, int depth) {
        auto left = sum(evaluate, depth);
        if (!is("==") && !is("!=") && !is("<") && !is("<=") && !is(">") && !is(">=")) return left;
        auto op = token.text;
        next();
        auto right = sum(evaluate, depth);
        if (!evaluate) return {};
        if (left.clipboard) left.text = clipboard();
        if (op == "==" || op == "!=") return boolean((left.text == right.text) == (op == "=="));
        auto a = numeric(left.text, line, "Ordered comparisons require finite numbers.");
        auto b = numeric(right.text, line, "Ordered comparisons require finite numbers.");
        return boolean(op == "<" ? a < b : op == "<=" ? a <= b : op == ">" ? a > b : a >= b);
    }
    Value negation(bool evaluate, int depth) {
        depthCheck(depth);
        if (take("not")) {
            auto result = negation(evaluate, depth + 1);
            return boolean(evaluate && !truth(result));
        }
        return comparison(evaluate, depth);
    }
    Value conjunction(bool evaluate, int depth) {
        auto left = negation(evaluate, depth);
        while (take("and")) {
            bool useRight = evaluate && truth(left);
            auto right = negation(useRight, depth);
            left = boolean(useRight && truth(right));
        }
        return left;
    }
    Value disjunction(bool evaluate, int depth) {
        auto left = conjunction(evaluate, depth);
        while (take("or")) {
            bool alreadyTrue = evaluate && truth(left);
            auto right = conjunction(evaluate && !alreadyTrue, depth);
            left = boolean(alreadyTrue || (evaluate && truth(right)));
        }
        return left;
    }
public:
    Parser(const std::string& source, int line,
        const std::function<std::string(const std::string&, ArgumentKind)>& resolve,
        const std::function<std::string()>& clipboard)
        : source(source), line(line), resolve(resolve), clipboard(clipboard) { next(); }
    bool parse() {
        auto result = disjunction(static_cast<bool>(resolve), 0);
        if (token.kind != Kind::end) fail("Unexpected token in condition.");
        return resolve && truth(result);
    }
};
}

bool condition(const std::string& expression, int line,
    const std::function<std::string(const std::string&, ArgumentKind)>& resolve,
    const std::function<std::string()>& readClipboard) {
    return Parser(expression, line, resolve, readClipboard).parse();
}
}
