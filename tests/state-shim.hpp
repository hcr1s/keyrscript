#pragma once
#include "../src/desktop.hpp"
SHORT WINAPI simulatedGetAsyncKeyState(int key);
BOOL WINAPI simulatedOpenClipboard(HWND owner);
BOOL WINAPI simulatedCloseClipboard();
BOOL WINAPI simulatedEmptyClipboard();
HANDLE WINAPI simulatedSetClipboardData(UINT format, HANDLE data);
HANDLE WINAPI simulatedGetClipboardData(UINT format);
BOOL WINAPI simulatedIsClipboardFormatAvailable(UINT format);
int sendaMain(int argc, wchar_t** argv);

// Test-build-only clipboard and key-state boundary; never included in production.
#define GetAsyncKeyState simulatedGetAsyncKeyState
#define OpenClipboard simulatedOpenClipboard
#define CloseClipboard simulatedCloseClipboard
#define EmptyClipboard simulatedEmptyClipboard
#define SetClipboardData simulatedSetClipboardData
#define GetClipboardData simulatedGetClipboardData
#define IsClipboardFormatAvailable simulatedIsClipboardFormatAvailable
#define wmain sendaTestEntry
