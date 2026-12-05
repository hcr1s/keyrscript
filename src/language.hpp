#pragma once

#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

namespace senda {

struct Error : std::runtime_error {
    Error(int line, const std::string& message);
};

struct Statement {
    std::string command;
    std::vector<std::string> arguments;
    std::vector<Statement> body;
    std::vector<Statement> otherwise;
    int line = 0;
    bool hasOtherwise = false;
};

std::string lower(std::string value);
bool isName(const std::string& value);
double numeric(const std::string& value, int line, const std::string& error);
std::vector<Statement> parse(const std::string& source);
std::string arithmetic(const std::string& expression, int line,
    const std::function<std::string(const std::string&)>& readVariable);

}
