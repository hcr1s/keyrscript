#include "window.hpp"
#include "language.hpp"
#include <charconv>
#include <exception>
#include <string_view>

namespace senda {
namespace {
bool equal(std::wstring_view a, std::wstring_view b) {
    return CompareStringOrdinal(a.data(), static_cast<int>(a.size()), b.data(), static_cast<int>(b.size()), TRUE) == CSTR_EQUAL;
}
struct Search {
    const WindowTarget& target;
    HWND found = nullptr;
    std::exception_ptr error;
};
BOOL CALLBACK visit(HWND window, LPARAM parameter) {
    auto& search = *reinterpret_cast<Search*>(parameter);
    try {
        if (matchesWindow(window, search.target)) { search.found = window; return FALSE; }
    } catch (...) { search.error = std::current_exception(); return FALSE; }
    return TRUE;
}
}

WindowTarget parseWindowTarget(const std::string& value, int line) {
    if (value.find('\0') != std::string::npos) throw Error(line, "Window selectors cannot contain NUL.");
    auto colon = value.find(':');
    auto prefix = lower(value.substr(0, colon));
    if (colon == std::string::npos || colon + 1 == value.size())
        throw Error(line, "Use a nonempty title:, exe:, class:, or id: window selector.");
    auto text = value.substr(colon + 1);
    WindowTarget target{};
    if (prefix == "id") {
        uintptr_t id = 0;
        auto result = std::from_chars(text.data(), text.data() + text.size(), id);
        if (result.ec != std::errc{} || result.ptr != text.data() + text.size())
            throw Error(line, "Window id must be an unsigned decimal handle.");
        target.kind = WindowTarget::Kind::id;
        target.id = reinterpret_cast<HWND>(id);
        return target;
    }
    if (prefix == "title") target.kind = WindowTarget::Kind::title;
    else if (prefix == "class") target.kind = WindowTarget::Kind::className;
    else if (prefix == "exe") {
        if (text.find_first_of("/\\:") != std::string::npos) throw Error(line, "exe: expects a filename, not a path.");
        target.kind = WindowTarget::Kind::executable;
    } else throw Error(line, "Unknown window selector; use title:, exe:, class:, or id:.");
    target.text = wide(text);
    if (target.text.size() > 32767) throw Error(line, "Window selector exceeds 32767 UTF-16 code units.");
    return target;
}

bool matchesWindow(HWND window, const WindowTarget& target) {
    if (!window || !IsWindowVisible(window) || GetAncestor(window, GA_ROOT) != window) return false;
    if (target.kind == WindowTarget::Kind::id) return window == target.id;
    std::wstring text;
    if (target.kind == WindowTarget::Kind::title) {
        // A fixed bound also handles titles changing between length and text queries.
        text.resize(32768);
        text.resize(GetWindowTextW(window, text.data(), static_cast<int>(text.size())));
        for (size_t i = 0; i + target.text.size() <= text.size(); ++i)
            if (equal(std::wstring_view(text).substr(i, target.text.size()), target.text)) return true;
        return false;
    }
    if (target.kind == WindowTarget::Kind::className) {
        text.resize(256);
        text.resize(GetClassNameW(window, text.data(), static_cast<int>(text.size())));
    } else {
        DWORD pid = 0;
        GetWindowThreadProcessId(window, &pid);
        auto process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!process) return false;
        wchar_t path[32768];
        DWORD length = 32768;
        auto read = QueryFullProcessImageNameW(process, 0, path, &length);
        CloseHandle(process);
        if (!read) return false;
        std::wstring_view full(path, length);
        text = full.substr(full.find_last_of(L"\\/") + 1);
    }
    return equal(text, target.text);
}

HWND findWindow(const WindowTarget& target) {
    if (target.kind == WindowTarget::Kind::id) return matchesWindow(target.id, target) ? target.id : nullptr;
    Search search{target, nullptr, {}};
    SetLastError(ERROR_SUCCESS);
    if (!EnumWindows(visit, reinterpret_cast<LPARAM>(&search)) && !search.found && !search.error)
        throw std::runtime_error("Cannot enumerate desktop windows (Windows error " + std::to_string(GetLastError()) + ").");
    if (search.error) std::rethrow_exception(search.error);
    return search.found;
}
}
