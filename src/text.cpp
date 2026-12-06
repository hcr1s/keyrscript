#include "text.hpp"
#include "desktop.hpp"
#include "language.hpp"
#include <algorithm>
#include <climits>

namespace senda {
namespace {
constexpr size_t maxTextBytes = 32 * 1024 * 1024;
constexpr TextCommand commands[] = {
    {"strlen", 2, 2}, {"substr", 3, 4}, {"strfind", 3, 4}, {"strreplace", 4, 4},
    {"strlower", 2, 2}, {"strupper", 2, 2}, {"trim", 2, 2}
};
void checkSize(size_t size, int line) {
    if (size > maxTextBytes) throw Error(line, "Text command input or result exceeds 32 MiB.");
}
bool lowSurrogate(wchar_t unit) { return unit >= 0xDC00 && unit <= 0xDFFF; }
size_t length(std::wstring_view text) {
    return std::count_if(text.begin(), text.end(), [](wchar_t unit) { return !lowSurrogate(unit); });
}
size_t offset(std::wstring_view text, size_t points) {
    size_t position = 0;
    while (position < text.size() && points) {
        ++position;
        if (position < text.size() && lowSurrogate(text[position])) ++position;
        --points;
    }
    return position;
}
std::wstring checkedWide(const std::string& text, int line) {
    checkSize(text.size(), line);
    return wide(text);
}
}

const TextCommand* findTextCommand(std::string_view name) {
    for (const auto& command : commands) if (command.name == name) return &command;
    return nullptr;
}

std::string evaluateText(const std::string& command, const std::vector<std::string>& args, int line) {
    const auto text = checkedWide(args[1], line);
    if (command == "strlen") return std::to_string(length(text));
    if (command == "substr") {
        auto start = integer(args[2], line, -INT_MAX, INT_MAX);
        if (!start) throw Error(line, "Substring positions start at 1; use -1 for the last character.");
        auto count = args.size() == 4 ? integer(args[3], line, 0, INT_MAX) : INT_MAX;
        const auto points = static_cast<int>(length(text));
        auto first = offset(text, start > 0 ? start - 1 : std::max(0, points + start));
        auto last = first + offset(std::wstring_view(text).substr(first), count);
        return utf8(text.substr(first, last - first));
    }
    if (command == "strfind") {
        const auto needle = checkedWide(args[2], line);
        if (needle.empty()) throw Error(line, "Search text cannot be empty.");
        auto start = args.size() == 4 ? integer(args[3], line, 1, INT_MAX) : 1;
        auto found = text.find(needle, offset(text, start - 1));
        return found == std::wstring::npos ? "0" : std::to_string(length(std::wstring_view(text).substr(0, found)) + 1);
    }
    if (command == "strreplace") {
        checkedWide(args[2], line);
        checkedWide(args[3], line);
        if (args[2].empty()) throw Error(line, "Search text cannot be empty.");
        std::string result;
        auto append = [&](std::string_view part) {
            checkSize(result.size() + part.size(), line);
            result.append(part);
        };
        size_t position = 0;
        for (;;) {
            const auto found = args[1].find(args[2], position);
            if (found == std::string::npos) break;
            append(std::string_view(args[1]).substr(position, found - position));
            append(args[3]);
            position = found + args[2].size();
        }
        append(std::string_view(args[1]).substr(position));
        return result;
    }
    if (command == "trim") {
        constexpr auto whitespace = " \t\r\n\v\f";
        const auto first = args[1].find_first_not_of(whitespace);
        return first == std::string::npos ? "" : args[1].substr(first, args[1].find_last_not_of(whitespace) - first + 1);
    }
    if (command == "strlower" || command == "strupper") {
        if (text.empty()) return {};
        const DWORD flags = command == "strlower" ? LCMAP_LOWERCASE : LCMAP_UPPERCASE;
        const int size = LCMapStringEx(LOCALE_NAME_INVARIANT, flags, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr, 0);
        if (!size) throw Error(line, "Cannot convert text case (Windows error " + std::to_string(GetLastError()) + ").");
        std::wstring result(size, L'\0');
        if (LCMapStringEx(LOCALE_NAME_INVARIANT, flags, text.data(), static_cast<int>(text.size()), result.data(), size, nullptr, nullptr, 0) != size)
            throw Error(line, "Cannot convert text case (Windows error " + std::to_string(GetLastError()) + ").");
        auto converted = utf8(result);
        checkSize(converted.size(), line);
        return converted;
    }
    throw Error(line, "Unknown text command.");
}
}
