#include "desktop.hpp"
#include "language.hpp"
#include <algorithm>
#include <charconv>
#include <climits>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace senda {
namespace {
constexpr SIZE_T maxTextBytes = 32 * 1024 * 1024;

std::runtime_error windowsError(const char* message) {
    return std::runtime_error(std::string(message) + " (Windows error " + std::to_string(GetLastError()) + ").");
}

std::string_view trim(std::string_view value) {
    constexpr std::string_view whitespace = " \t\r\n\v\f";
    const auto start = value.find_first_not_of(whitespace);
    if (start == std::string_view::npos) return {};
    return value.substr(start, value.find_last_not_of(whitespace) - start + 1);
}

constexpr std::pair<std::string_view, uint16_t> keyNames[] = {
    {"none", 0},
    {"lbutton", 1},
    {"rbutton", 2},
    {"cancel", 3},
    {"mbutton", 4},
    {"xbutton1", 5},
    {"xbutton2", 6},
    {"back", 8},
    {"tab", 9},
    {"linefeed", 10},
    {"clear", 12},
    {"return", 13},
    {"enter", 13},
    {"shiftkey", 16},
    {"controlkey", 17},
    {"menu", 18},
    {"pause", 19},
    {"capslock", 20},
    {"capital", 20},
    {"hangulmode", 21},
    {"hanguelmode", 21},
    {"kanamode", 21},
    {"junjamode", 23},
    {"finalmode", 24},
    {"hanjamode", 25},
    {"kanjimode", 25},
    {"escape", 27},
    {"imeconvert", 28},
    {"imenonconvert", 29},
    {"imeaccept", 30},
    {"imeaceept", 30},
    {"imemodechange", 31},
    {"space", 32},
    {"prior", 33},
    {"pageup", 33},
    {"pagedown", 34},
    {"next", 34},
    {"end", 35},
    {"home", 36},
    {"left", 37},
    {"up", 38},
    {"right", 39},
    {"down", 40},
    {"select", 41},
    {"print", 42},
    {"execute", 43},
    {"snapshot", 44},
    {"printscreen", 44},
    {"insert", 45},
    {"delete", 46},
    {"help", 47},
    {"d0", 48},
    {"d1", 49},
    {"d2", 50},
    {"d3", 51},
    {"d4", 52},
    {"d5", 53},
    {"d6", 54},
    {"d7", 55},
    {"d8", 56},
    {"d9", 57},
    {"a", 65},
    {"b", 66},
    {"c", 67},
    {"d", 68},
    {"e", 69},
    {"f", 70},
    {"g", 71},
    {"h", 72},
    {"i", 73},
    {"j", 74},
    {"k", 75},
    {"l", 76},
    {"m", 77},
    {"n", 78},
    {"o", 79},
    {"p", 80},
    {"q", 81},
    {"r", 82},
    {"s", 83},
    {"t", 84},
    {"u", 85},
    {"v", 86},
    {"w", 87},
    {"x", 88},
    {"y", 89},
    {"z", 90},
    {"lwin", 91},
    {"rwin", 92},
    {"apps", 93},
    {"sleep", 95},
    {"numpad0", 96},
    {"numpad1", 97},
    {"numpad2", 98},
    {"numpad3", 99},
    {"numpad4", 100},
    {"numpad5", 101},
    {"numpad6", 102},
    {"numpad7", 103},
    {"numpad8", 104},
    {"numpad9", 105},
    {"multiply", 106},
    {"add", 107},
    {"separator", 108},
    {"subtract", 109},
    {"decimal", 110},
    {"divide", 111},
    {"f1", 112},
    {"f2", 113},
    {"f3", 114},
    {"f4", 115},
    {"f5", 116},
    {"f6", 117},
    {"f7", 118},
    {"f8", 119},
    {"f9", 120},
    {"f10", 121},
    {"f11", 122},
    {"f12", 123},
    {"f13", 124},
    {"f14", 125},
    {"f15", 126},
    {"f16", 127},
    {"f17", 128},
    {"f18", 129},
    {"f19", 130},
    {"f20", 131},
    {"f21", 132},
    {"f22", 133},
    {"f23", 134},
    {"f24", 135},
    {"numlock", 144},
    {"scroll", 145},
    {"lshiftkey", 160},
    {"rshiftkey", 161},
    {"lcontrolkey", 162},
    {"rcontrolkey", 163},
    {"lmenu", 164},
    {"rmenu", 165},
    {"browserback", 166},
    {"browserforward", 167},
    {"browserrefresh", 168},
    {"browserstop", 169},
    {"browsersearch", 170},
    {"browserfavorites", 171},
    {"browserhome", 172},
    {"volumemute", 173},
    {"volumedown", 174},
    {"volumeup", 175},
    {"medianexttrack", 176},
    {"mediaprevioustrack", 177},
    {"mediastop", 178},
    {"mediaplaypause", 179},
    {"launchmail", 180},
    {"selectmedia", 181},
    {"launchapplication1", 182},
    {"launchapplication2", 183},
    {"oem1", 186},
    {"oemsemicolon", 186},
    {"oemplus", 187},
    {"oemcomma", 188},
    {"oemminus", 189},
    {"oemperiod", 190},
    {"oemquestion", 191},
    {"oem2", 191},
    {"oem3", 192},
    {"oemtilde", 192},
    {"oemopenbrackets", 219},
    {"oem4", 219},
    {"oem5", 220},
    {"oempipe", 220},
    {"oemclosebrackets", 221},
    {"oem6", 221},
    {"oem7", 222},
    {"oemquotes", 222},
    {"oem8", 223},
    {"oembackslash", 226},
    {"oem102", 226},
    {"processkey", 229},
    {"packet", 231},
    {"attn", 246},
    {"crsel", 247},
    {"exsel", 248},
    {"eraseeof", 249},
    {"play", 250},
    {"zoom", 251},
    {"noname", 252},
    {"pa1", 253},
    {"oemclear", 254},
};

bool validKey(unsigned key) {
    if (key == 0 || key == 1 || key == 2 || key == 4 || key == 5 || key == 6 || key > 254) return false;
    return std::any_of(std::begin(keyNames), std::end(keyNames), [key](const auto& entry) { return entry.second == key; });
}

INPUT keyEvent(uint16_t key, uint16_t scan, DWORD flags) {
    INPUT input{};
    input.type = INPUT_KEYBOARD;
    input.ki.wVk = key;
    input.ki.wScan = scan;
    input.ki.dwFlags = flags;
    return input;
}

INPUT mouseEvent(DWORD flags) {
    INPUT input{};
    input.type = INPUT_MOUSE;
    input.mi.dwFlags = flags;
    return input;
}

void send(std::vector<INPUT>& events) {
    if (events.empty()) return;
    if (events.size() > std::numeric_limits<UINT>::max()) throw std::runtime_error("Too many input events.");
    if (SendInput(static_cast<UINT>(events.size()), events.data(), sizeof(INPUT)) != events.size())
        throw windowsError("Windows did not accept synthetic input; check target elevation and desktop state");
}

void release(INPUT input) noexcept { SendInput(1, &input, sizeof(INPUT)); }

void unlock(HGLOBAL memory) {
    SetLastError(ERROR_SUCCESS);
    if (!GlobalUnlock(memory) && GetLastError() != ERROR_SUCCESS) throw windowsError("Could not unlock clipboard text");
}

class Clipboard {
public:
    explicit Clipboard(HWND owner) {
        for (int attempt = 0; !OpenClipboard(owner); ++attempt) {
            if (attempt == 9) throw windowsError("The clipboard is unavailable or busy");
            Sleep(50);
        }
    }
    Clipboard(const Clipboard&) = delete;
    Clipboard& operator=(const Clipboard&) = delete;
    ~Clipboard() { if (opened_) CloseClipboard(); }
    void close() {
        if (!CloseClipboard()) throw windowsError("Could not close the clipboard");
        opened_ = false;
    }
private:
    bool opened_ = true;
};
}

std::wstring wide(const std::string& value) {
    if (value.empty()) return {};
    if (value.size() > INT_MAX) throw std::runtime_error("UTF-8 text is too large.");
    const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), nullptr, 0);
    if (size == 0) throw windowsError("Invalid UTF-8 text");
    std::wstring result(size, L'\0');
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), result.data(), size) != size)
        throw windowsError("Could not decode UTF-8 text");
    return result;
}

std::string utf8(const std::wstring& value) {
    if (value.empty()) return {};
    if (value.size() > INT_MAX) throw std::runtime_error("UTF-16 text is too large.");
    const int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
    if (size == 0) throw windowsError("Invalid UTF-16 text");
    std::string result(size, '\0');
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), result.data(), size, nullptr, nullptr) != size)
        throw windowsError("Could not encode UTF-16 text");
    return result;
}

namespace {
std::wstring environmentName(const std::string& name) {
    auto converted = wide(name);
    if (converted.empty() || converted.size() > 32767 || converted.find_first_of(std::wstring(L"=\0", 2)) != std::wstring::npos)
        throw std::runtime_error("Environment name must contain 1 to 32767 UTF-16 code units, without '=' or NUL.");
    return converted;
}
}

std::optional<std::string> getEnvironment(const std::string& name) {
    auto key = environmentName(name);
    std::wstring buffer(32768, L'\0');
    SetLastError(ERROR_SUCCESS);
    auto size = GetEnvironmentVariableW(key.c_str(), buffer.data(), static_cast<DWORD>(buffer.size()));
    if (size == 0) {
        auto error = GetLastError();
        if (error == ERROR_ENVVAR_NOT_FOUND) return std::nullopt;
        if (error != ERROR_SUCCESS) throw windowsError("Cannot read environment variable");
    }
    if (size >= buffer.size()) throw std::runtime_error("Environment value exceeds 32767 UTF-16 code units.");
    buffer.resize(size);
    return utf8(buffer);
}

void setEnvironment(const std::string& name, const std::optional<std::string>& value) {
    auto key = environmentName(name);
    auto converted = value ? wide(*value) : std::wstring{};
    if (converted.size() > 32767 || converted.find(L'\0') != std::wstring::npos)
        throw std::runtime_error("Environment value must contain at most 32767 UTF-16 code units, without NUL.");
    if (!SetEnvironmentVariableW(key.c_str(), value ? converted.c_str() : nullptr)) {
        if (!value && GetLastError() == ERROR_ENVVAR_NOT_FOUND) return;
        throw windowsError("Cannot update environment variable");
    }
}

uint16_t parseKey(const std::string& name, int line) {
    const std::string normalized = lower(std::string(trim(name)));
    for (const auto& [keyName, code] : keyNames) if (keyName == normalized && validKey(code)) return code;
    unsigned numeric = 0;
    std::string_view digits = normalized;
    if (!digits.empty() && digits.front() == '+') digits.remove_prefix(1);
    const auto parsed = std::from_chars(digits.data(), digits.data() + digits.size(), numeric);
    if (parsed.ec == std::errc{} && parsed.ptr == digits.data() + digits.size() && validKey(numeric)) return static_cast<uint16_t>(numeric);
    throw Error(line, "Invalid key '" + name + "'.");
}

std::vector<uint16_t> parseChord(const std::string& chord, int line) {
    std::string value = chord;
    if (value.size() >= 2 && value.front() == '`' && value.back() == '`') value = value.substr(1, value.size() - 2);
    std::string modifiers;
    std::size_t prefix = value.find_first_not_of("^!+#");
    if (prefix == std::string::npos) prefix = value.size();
    for (std::size_t i = 0; i < prefix; ++i) {
        switch (value[i]) {
            case '^': modifiers += "Ctrl+"; break;
            case '!': modifiers += "Alt+"; break;
            case '+': modifiers += "Shift+"; break;
            case '#': modifiers += "Win+"; break;
        }
    }
    if (prefix) value = modifiers + value.substr(prefix);
    std::vector<std::string> parts;
    for (size_t start = 0;;) {
        const auto end = value.find('+', start);
        const auto part = value.substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (trim(part).empty() || parts.size() >= 5) throw Error(line, "Invalid key chord.");
        parts.push_back(part);
        if (end == std::string::npos) break;
        start = end + 1;
    }
    std::vector<uint16_t> keys;
    for (size_t i = 0; i + 1 < parts.size(); ++i) {
        const auto part = lower(std::string(trim(parts[i])));
        uint16_t key;
        if (part == "ctrl" || part == "control") key = VK_CONTROL;
        else if (part == "alt") key = VK_MENU;
        else if (part == "shift") key = VK_SHIFT;
        else if (part == "win") key = VK_LWIN;
        else throw Error(line, "Unknown modifier '" + parts[i] + "'.");
        if (std::find(keys.begin(), keys.end(), key) != keys.end()) throw Error(line, "Duplicate modifier.");
        keys.push_back(key);
    }
    const auto last = parseKey(parts.back(), line);
    if (std::find(keys.begin(), keys.end(), last) != keys.end()) throw Error(line, "Key repeats a modifier.");
    keys.push_back(last);
    return keys;
}

unsigned hotkeyModifiers(const std::vector<uint16_t>& keys) {
    if (keys.empty()) throw std::runtime_error("Hotkey must contain a key.");
    unsigned modifiers = MOD_NOREPEAT;
    for (size_t i = 0; i + 1 < keys.size(); ++i) {
        switch (keys[i]) {
            case VK_CONTROL: modifiers |= MOD_CONTROL; break;
            case VK_MENU: modifiers |= MOD_ALT; break;
            case VK_SHIFT: modifiers |= MOD_SHIFT; break;
            case VK_LWIN: modifiers |= MOD_WIN; break;
            default: throw std::runtime_error("Invalid hotkey modifier.");
        }
    }
    return modifiers;
}

void sendKey(uint16_t key, bool down) {
    std::vector<INPUT> events{keyEvent(key, 0, down ? 0 : KEYEVENTF_KEYUP)};
    send(events);
}

void sendChord(const std::vector<uint16_t>& keys, const std::set<uint16_t>& held) {
    std::vector<uint16_t> pressed;
    std::vector<INPUT> events;
    for (const auto key : keys) if (!held.contains(key)) { pressed.push_back(key); events.push_back(keyEvent(key, 0, 0)); }
    for (auto key = pressed.rbegin(); key != pressed.rend(); ++key) events.push_back(keyEvent(*key, 0, KEYEVENTF_KEYUP));
    try { send(events); }
    catch (...) { for (auto key = pressed.rbegin(); key != pressed.rend(); ++key) release(keyEvent(*key, 0, KEYEVENTF_KEYUP)); throw; }
}

void sendText(const std::string& value) {
    const auto text = wide(value);
    for (size_t start = 0; start < text.size();) {
        auto length = std::min<size_t>(128, text.size() - start);
        if (start + length < text.size() && text[start + length - 1] >= 0xD800 && text[start + length - 1] <= 0xDBFF) --length;
        std::vector<INPUT> events;
        events.reserve(length * 2);
        for (size_t i = start; i < start + length; ++i) {
            events.push_back(keyEvent(0, text[i], KEYEVENTF_UNICODE));
            events.push_back(keyEvent(0, text[i], KEYEVENTF_UNICODE | KEYEVENTF_KEYUP));
        }
        try { send(events); }
        catch (...) {
            for (size_t i = start; i < start + length; ++i) release(keyEvent(0, text[i], KEYEVENTF_UNICODE | KEYEVENTF_KEYUP));
            throw;
        }
        start += length;
    }
}

MouseButton parseMouseButton(const std::string& value, int line) {
    auto name = lower(std::string(trim(value)));
    if (name == "left" || name == "lbutton") return MouseButton::left;
    if (name == "right" || name == "rbutton") return MouseButton::right;
    if (name == "middle" || name == "mbutton") return MouseButton::middle;
    if (name == "x1" || name == "xbutton1") return MouseButton::x1;
    if (name == "x2" || name == "xbutton2") return MouseButton::x2;
    throw Error(line, "Expected mouse button left, right, middle, x1, or x2.");
}

bool parseDownState(const std::string& value, int line) {
    auto state = lower(std::string(trim(value)));
    if (state == "down") return true;
    if (state == "up") return false;
    throw Error(line, "Expected input state 'down' or 'up'.");
}

INPUT mouseButtonInput(MouseButton button, bool down) {
    switch (button) {
        case MouseButton::left: return mouseEvent(down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP);
        case MouseButton::right: return mouseEvent(down ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP);
        case MouseButton::middle: return mouseEvent(down ? MOUSEEVENTF_MIDDLEDOWN : MOUSEEVENTF_MIDDLEUP);
        case MouseButton::x1:
        case MouseButton::x2: {
            auto input = mouseEvent(down ? MOUSEEVENTF_XDOWN : MOUSEEVENTF_XUP);
            input.mi.mouseData = button == MouseButton::x1 ? XBUTTON1 : XBUTTON2;
            return input;
        }
    }
    throw std::runtime_error("Invalid mouse button.");
}

INPUT wheelInput(int ticks, bool horizontal) {
    if (ticks < -10000 || ticks > 10000) throw std::runtime_error("Scroll ticks must be from -10000 to 10000.");
    auto input = mouseEvent(horizontal ? MOUSEEVENTF_HWHEEL : MOUSEEVENTF_WHEEL);
    input.mi.mouseData = static_cast<DWORD>(ticks * WHEEL_DELTA);
    return input;
}

void sendMouseButton(MouseButton button, bool down) {
    std::vector<INPUT> events{mouseButtonInput(button, down)};
    send(events);
}

void click(MouseButton button) {
    std::vector<INPUT> events{mouseButtonInput(button, true), mouseButtonInput(button, false)};
    try { send(events); }
    catch (...) { release(mouseButtonInput(button, false)); throw; }
}

void scroll(int ticks, bool horizontal) {
    std::vector<INPUT> events{wheelInput(ticks, horizontal)};
    if (ticks != 0) send(events);
}

POINT cursorPosition() {
    POINT point{};
    if (!GetCursorPos(&point)) throw windowsError("Could not read the cursor position");
    return point;
}

void moveCursor(int x, int y) { if (!SetCursorPos(x, y)) throw windowsError("Could not move the cursor"); }

void moveCursorBy(int dx, int dy) {
    auto point = cursorPosition();
    int64_t x = static_cast<int64_t>(point.x) + dx, y = static_cast<int64_t>(point.y) + dy;
    if (x < INT_MIN || x > INT_MAX || y < INT_MIN || y > INT_MAX)
        throw std::runtime_error("Relative cursor position is outside the coordinate range.");
    moveCursor(static_cast<int>(x), static_cast<int>(y));
}

HGLOBAL allocateClipboardText(const std::wstring& value) {
    if (value.find(L'\0') != std::wstring::npos) throw std::runtime_error("Clipboard text cannot contain a NUL character.");
    if (value.size() >= maxTextBytes / sizeof(wchar_t)) throw std::runtime_error("Clipboard text exceeds 32 MiB.");
    const auto bytes = (value.size() + 1) * sizeof(wchar_t);
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!memory) throw windowsError("Could not allocate clipboard text");
    try {
        auto pointer = static_cast<wchar_t*>(GlobalLock(memory));
        if (!pointer) throw windowsError("Could not lock clipboard text");
        std::memcpy(pointer, value.c_str(), bytes);
        unlock(memory);
        return memory;
    } catch (...) { GlobalFree(memory); throw; }
}

std::wstring readClipboardText(HGLOBAL memory) {
    const auto bytes = GlobalSize(memory);
    if (bytes == 0) throw windowsError("Could not determine clipboard text size");
    if (bytes > maxTextBytes || bytes % sizeof(wchar_t) != 0) throw std::runtime_error("Clipboard text has an invalid size.");
    const auto pointer = static_cast<const wchar_t*>(GlobalLock(memory));
    if (!pointer) throw windowsError("Could not lock clipboard text");
    std::wstring result;
    try {
        const auto end = pointer + bytes / sizeof(wchar_t);
        const auto terminator = std::find(pointer, end, L'\0');
        if (terminator == end) throw std::runtime_error("Clipboard text is missing its terminator.");
        result.assign(pointer, terminator);
    } catch (...) { GlobalUnlock(memory); throw; }
    unlock(memory);
    return result;
}

void setClipboardText(HWND owner, const std::string& value) {
    if (!owner) throw std::runtime_error("Clipboard writes require an owner window.");
    auto text = wide(value);
    if (text.find(L'\0') != std::wstring::npos) throw std::runtime_error("Clipboard text cannot contain a NUL character.");
    if (text.size() >= maxTextBytes / sizeof(wchar_t)) throw std::runtime_error("Clipboard text exceeds 32 MiB.");
    HGLOBAL memory = text.empty() ? nullptr : allocateClipboardText(text);
    try {
        Clipboard clipboard(owner);
        if (!EmptyClipboard()) throw windowsError("Could not clear the clipboard");
        if (memory) {
            if (!SetClipboardData(CF_UNICODETEXT, memory)) throw windowsError("Could not set clipboard text");
            memory = nullptr;
        }
        clipboard.close();
    } catch (...) { if (memory) GlobalFree(memory); throw; }
}

std::string getClipboardText(HWND owner) {
    Clipboard clipboard(owner);
    std::string result;
    if (IsClipboardFormatAvailable(CF_UNICODETEXT)) {
        const auto memory = static_cast<HGLOBAL>(GetClipboardData(CF_UNICODETEXT));
        if (!memory) throw windowsError("Could not read clipboard text");
        result = utf8(readClipboardText(memory));
    }
    clipboard.close();
    return result;
}
}
