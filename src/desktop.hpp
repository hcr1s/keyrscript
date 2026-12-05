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
void click();
void moveCursor(int x, int y);
void setClipboardText(HWND owner, const std::string& value);
std::string getClipboardText(HWND owner);
HGLOBAL allocateClipboardText(const std::wstring& value);
std::wstring readClipboardText(HGLOBAL memory);
}
