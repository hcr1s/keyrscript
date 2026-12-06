#include "../src/desktop.hpp"
#include "../src/language.hpp"
#include <iostream>
#include <cstring>
#include <functional>

using namespace senda;
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
void fails(const std::function<void()>& action, const char* message = "") {
    try { action(); } catch (const std::exception& error) {
        require(std::string(error.what()).find(message) != std::string::npos, "Unexpected validation error.");
        return;
    }
    throw std::runtime_error("Expected a validation failure.");
}

int main() {
    try {
        const std::string unicode = "Hello \"Unicode\": \xc3\xa9\xce\xa9\xf0\x9f\x98\x80";
        for (const auto& text : {std::string{}, unicode, std::string(8192, 'x')}) {
            auto value = wide(text);
            require(utf8(value) == text, "Unicode conversion failed.");
            auto memory = allocateClipboardText(value);
            try { require(readClipboardText(memory) == value, "Clipboard memory roundtrip failed."); }
            catch (...) { GlobalFree(memory); throw; }
            GlobalFree(memory);
        }
        fails([] { wide("\xc0\xaf"); });
        fails([] { utf8(std::wstring(1, 0xD800)); });
        auto malformed = GlobalAlloc(GMEM_MOVEABLE, 8);
        require(malformed != nullptr, "Test allocation failed.");
        auto data = GlobalLock(malformed);
        if (!data) { GlobalFree(malformed); throw std::runtime_error("Test lock failed."); }
        std::memset(data, 0x41, GlobalSize(malformed));
        GlobalUnlock(malformed);
        try { fails([&] { readClipboardText(malformed); }); }
        catch (...) { GlobalFree(malformed); throw; }
        GlobalFree(malformed);
        // Invalid values must fail before attempting to open or clear the user's clipboard.
        fails([] { setClipboardText(reinterpret_cast<HWND>(1), std::string("bad\0text", 8)); }, "NUL");
        fails([] { setClipboardText(reinterpret_cast<HWND>(1), std::string(16 * 1024 * 1024, 'x')); }, "32 MiB");
        require(parseKey("Enter", 1) == VK_RETURN && parseKey("Return", 1) == VK_RETURN, "Key aliases failed.");
        require(parseKey("65", 1) == 'A', "Numeric key compatibility failed.");
        for (const auto& key : {"None", "LButton", "255", "NotAKey", "-1", "+-1"}) fails([&] { parseKey(key, 1); });
        require(parseChord("Ctrl + Shift + A", 1) == std::vector<uint16_t>{VK_CONTROL, VK_SHIFT, 'A'}, "Chord parsing failed.");
        require((hotkeyModifiers(parseChord("Ctrl+Alt+G", 1)) & (MOD_CONTROL | MOD_ALT)) == (MOD_CONTROL | MOD_ALT), "Hotkey flags failed.");
        for (const auto& chord : {"Ctrl+Ctrl+A", "Ctrl++A", "Bad+A", "Ctrl+ControlKey"}) fails([&] { parseChord(chord, 1); });
        require(arithmetic("1e-999", 1, [](const auto&) { return "0"; }) == "0", "Finite underflow changed.");
        fails([] { numeric("+-1", 1, "Invalid number"); });
        require(parseMouseButton(" RIGHT ", 1) == MouseButton::right && parseMouseButton("XButton2", 1) == MouseButton::x2, "Mouse aliases failed.");
        for (const auto& name : {"", "wheel", "keyboard", "6"}) fails([&] { parseMouseButton(name, 1); });
        auto right = mouseButtonInput(MouseButton::right, true);
        require(right.type == INPUT_MOUSE && right.mi.dwFlags == MOUSEEVENTF_RIGHTDOWN && right.mi.mouseData == 0, "Right-button Windows input contract failed.");
        auto middle = mouseButtonInput(MouseButton::middle, false);
        require(middle.mi.dwFlags == MOUSEEVENTF_MIDDLEUP && middle.mi.mouseData == 0, "Middle-button release contract failed.");
        auto x1 = mouseButtonInput(MouseButton::x1, true), x2 = mouseButtonInput(MouseButton::x2, false);
        require(x1.mi.dwFlags == MOUSEEVENTF_XDOWN && x1.mi.mouseData == XBUTTON1 && x2.mi.dwFlags == MOUSEEVENTF_XUP && x2.mi.mouseData == XBUTTON2, "Extra-button identity/direction failed.");
        auto vertical = wheelInput(-3, false), horizontal = wheelInput(2, true);
        require(vertical.mi.dwFlags == MOUSEEVENTF_WHEEL && static_cast<LONG>(vertical.mi.mouseData) == -360 && horizontal.mi.dwFlags == MOUSEEVENTF_HWHEEL && horizontal.mi.mouseData == 240, "Wheel units/sign/axis contract failed.");
        require(wheelInput(10000, false).mi.mouseData == 1200000 && static_cast<LONG>(wheelInput(-10000, true).mi.mouseData) == -1200000, "Wheel bounds failed.");
        fails([] { wheelInput(10001, false); });
        fails([] { wheelInput(-10001, true); });
        int clipboardReads = 0;
        auto expand = [](const std::string& value, ArgumentKind kind) {
            if (kind == ArgumentKind::variable) throw std::runtime_error("Unexpected variable read.");
            return value;
        };
        auto clipboard = [&] { ++clipboardReads; return std::string("hello"); };
        require(condition("true or clipboard == \"hello\"", 1, expand, clipboard), "Short-circuit OR failed.");
        require(!condition("false and clipboard == \"hello\"", 1, expand, clipboard), "Short-circuit AND failed.");
        require(clipboardReads == 0, "Skipped condition read the clipboard.");
        require(condition("clipboard == \"hello\" and 1 < 2", 1, expand, clipboard), "Clipboard condition failed.");
        require(clipboardReads == 1, "Clipboard condition was evaluated more than once.");
        require(condition("\"clipboard\" == \"clipboard\"", 1, expand, clipboard), "Quoted clipboard text was not literal.");
        require(clipboardReads == 1, "Quoted clipboard value read the clipboard.");
        std::cout << "Native boundary checks passed (Unicode, clipboard memory, keys, mouse input formats, numeric limits). No clipboard opened or input sent.\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
