#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace senda {
struct TextCommand {
    std::string_view name;
    size_t minimum;
    size_t maximum;
};
const TextCommand* findTextCommand(std::string_view name);
std::string evaluateText(const std::string& command, const std::vector<std::string>& arguments, int line);
}
