#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstdint>
#include <set>
#include <optional>
#include <string>
#include <vector>

namespace senda {
std::wstring wide(const std::string& value);
std::string utf8(const std::wstring& value);
uint16_t parseKey(const std::string& name, int line);
std::vector<uint16_t> parseChord(const std::string& chord, int line);
unsigned hotkeyModifiers(const std::vector<uint16_t>& keys);
void sendKey(uint16_t key, bool down);
void sendChord(const std::vector<uint16_t>& keys, const std::set<uint16_t>& held);
void sendText(const std::string& value);
enum class MouseButton : uint16_t { left = VK_LBUTTON, right = VK_RBUTTON, middle = VK_MBUTTON, x1 = VK_XBUTTON1, x2 = VK_XBUTTON2 };
MouseButton parseMouseButton(const std::string& value, int line);
bool parseDownState(const std::string& value, int line);
INPUT mouseButtonInput(MouseButton button, bool down);
INPUT wheelInput(int ticks, bool horizontal);
void sendMouseButton(MouseButton button, bool down);
void click(MouseButton button = MouseButton::left);
void scroll(int ticks, bool horizontal);
POINT cursorPosition();
void moveCursor(int x, int y);
void moveCursorBy(int dx, int dy);
void setClipboardText(HWND owner, const std::string& value);
std::string getClipboardText(HWND owner);
HGLOBAL allocateClipboardText(const std::wstring& value);
std::wstring readClipboardText(HGLOBAL memory);
std::optional<std::string> getEnvironment(const std::string& name);
void setEnvironment(const std::string& name, const std::optional<std::string>& value);
}
