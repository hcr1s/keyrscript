#pragma once

#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

namespace senda {

struct Error : std::runtime_error {
    int line;
    std::string detail;
    std::string source;
    Error(int line, const std::string& message, const std::string& source = {});
};

enum class ArgumentKind { literal, variable, formatted };

struct Statement {
    std::string command;
    std::vector<std::string> arguments;
    std::vector<ArgumentKind> argumentKinds;
    std::vector<Statement> body;
    std::vector<Statement> otherwise;
    std::vector<Statement> finalizer;
    int line = 0;
    bool hasOtherwise = false;
    bool hasFinally = false;
    std::string errorName;
    std::string destination;
    std::string expression;
    std::string source;
};

std::string lower(std::string value);
bool isName(const std::string& value);
bool isVariableName(const std::string& value);
ArgumentKind argumentKind(const std::string& value, bool quoted, bool formatted = false);
std::string interpolate(const std::string& value, bool formatted, int line,
    const std::function<std::string(const std::string&)>& readVariable);
double numeric(const std::string& value, int line, const std::string& error);
int integer(std::string text, int line, int minimum, int maximum);
double mathFunction(const std::string& name, const std::vector<double>& arguments, int line, bool evaluate);
std::string formatNumber(double value, int line);
std::vector<Statement> parse(const std::string& source, bool checkFunctions = true);
void validateFunctions(const std::vector<Statement>& statements);
std::string arithmetic(const std::string& expression, int line,
    const std::function<std::string(const std::string&)>& readVariable);
bool condition(const std::string& expression, int line,
    const std::function<std::string(const std::string&, ArgumentKind)>& resolve,
    const std::function<std::string()>& readClipboard);

}
