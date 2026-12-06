#pragma once
#include "desktop.hpp"

namespace senda {
struct WindowTarget {
    enum class Kind { title, executable, className, id } kind;
    std::wstring text;
    HWND id = nullptr;
};
WindowTarget parseWindowTarget(const std::string& value, int line);
bool matchesWindow(HWND window, const WindowTarget& target);
HWND findWindow(const WindowTarget& target);
}
