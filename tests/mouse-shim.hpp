#pragma once
#include "../src/desktop.hpp"

UINT WINAPI simulatedSendInput(UINT count, LPINPUT inputs, int size);
BOOL WINAPI simulatedGetCursorPos(LPPOINT point);
BOOL WINAPI simulatedSetCursorPos(int x, int y);
int sendaMain(int argc, wchar_t** argv);

// Test-build-only Win32 boundary; production builds do not include this header.
#define SendInput simulatedSendInput
#define GetCursorPos simulatedGetCursorPos
#define SetCursorPos simulatedSetCursorPos
#define wmain sendaTestEntry
