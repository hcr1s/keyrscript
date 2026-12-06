#include "mouse-shim.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
std::vector<MOUSEINPUT> events;
POINT position{100, 200};
int moves = 0;
bool cancelOnDown = false, failMove = false, failClick = false;
void require(bool valid, const char* message) { if (!valid) throw std::runtime_error(message); }
void reset() { events.clear(); position = {100, 200}; moves = 0; cancelOnDown = failMove = failClick = false; }
void balanced(DWORD down, DWORD up, DWORD data = 0) {
    int count = 0;
    for (const auto& event : events) {
        if (event.mouseData != data) continue;
        if (event.dwFlags == down) ++count;
        if (event.dwFlags == up) --count;
        require(count >= 0 && count <= 1, "Invalid button transition.");
    }
    require(count == 0, "Script left a simulated button held.");
}
}

UINT WINAPI simulatedSendInput(UINT count, LPINPUT inputs, int size) {
    require(size == sizeof(INPUT), "Wrong Windows input structure size.");
    UINT accepted = failClick && count == 2 ? 1 : count;
    failClick = false;
    for (UINT i = 0; i < accepted; ++i) {
        require(inputs[i].type == INPUT_MOUSE, "Unexpected keyboard input.");
        events.push_back(inputs[i].mi);
        if (cancelOnDown && (inputs[i].mi.dwFlags & (MOUSEEVENTF_LEFTDOWN | MOUSEEVENTF_RIGHTDOWN | MOUSEEVENTF_MIDDLEDOWN | MOUSEEVENTF_XDOWN))) {
            cancelOnDown = false;
            PostQuitMessage(0);
        }
    }
    return accepted;
}
BOOL WINAPI simulatedGetCursorPos(LPPOINT point) { *point = position; return TRUE; }
BOOL WINAPI simulatedSetCursorPos(int x, int y) {
    if (failMove) { SetLastError(ERROR_ACCESS_DENIED); return FALSE; }
    position = {x, y}; ++moves; return TRUE;
}

int main() {
    auto file = std::filesystem::temp_directory_path() / (L"senda-mouse-sim-" + std::to_wstring(GetCurrentProcessId()) + L".senda");
    struct Cleanup { std::filesystem::path path; ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); } } cleanup{file};
    try {
        auto run = [&](const std::string& source, int expected = 0) {
            { std::ofstream stream(file, std::ios::binary); stream << source; require(static_cast<bool>(stream), "Could not write script fixture."); }
            std::wstring name = L"senda-mouse-tests", path = file.wstring();
            wchar_t* args[]{name.data(), path.data()};
            require(sendaMain(2, args) == expected, "Unexpected script exit code.");
        };
        run("click()\nclick(\"right\")\nclick(\"middle\")\nclick(\"x1\")\nclick(\"x2\")\nscroll(-3)\nscrollx(2)\n");
        require(events.size() == 12 && events[10].dwFlags == MOUSEEVENTF_WHEEL && static_cast<LONG>(events[10].mouseData) == -360 && events[11].dwFlags == MOUSEEVENTF_HWHEEL && events[11].mouseData == 240, "Click/scroll dispatch failed.");
        balanced(MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP); balanced(MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_RIGHTUP);
        balanced(MOUSEEVENTF_MIDDLEDOWN, MOUSEEVENTF_MIDDLEUP); balanced(MOUSEEVENTF_XDOWN, MOUSEEVENTF_XUP, XBUTTON1); balanced(MOUSEEVENTF_XDOWN, MOUSEEVENTF_XUP, XBUTTON2);
        reset();
        run("let x \"global\"\ncall probe\nif x != \"global\" {\nprint(missing)\n}\nfunction probe {\nmousepos(x,y)\nif x != 100 or y != 200 {\nprint(missing)\n}\nmoverel(-20,15)\nmousepos(x,y)\nif x != 80 or y != 215 {\nprint(missing)\n}\n}\n");
        require(position.x == 80 && position.y == 215 && moves == 1, "Relative movement or query failed.");
        reset(); run("mousedown(\"x1\")\nmousedown(\"x1\")\nexit()\n");
        require(events.size() == 2, "Repeated press was not suppressed."); balanced(MOUSEEVENTF_XDOWN, MOUSEEVENTF_XUP, XBUTTON1);
        reset(); run("mousedown(\"middle\")\nprint(missing)\n", 1); balanced(MOUSEEVENTF_MIDDLEDOWN, MOUSEEVENTF_MIDDLEUP);
        reset(); run("try {\nmousedown(\"middle\")\nthrow(\"fixture\")\n}\ncatch problem {\n}\nfinally {\nmouseup(\"middle\")\n}\n");
        require(events.size() == 2, "Caught failure/finally sent duplicate button releases."); balanced(MOUSEEVENTF_MIDDLEDOWN, MOUSEEVENTF_MIDDLEUP);
        reset(); run("mousedown(\"left\")\nclick()\n", 1);
        require(events.size() == 2, "Click changed an already-held button."); balanced(MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP);
        reset(); run("mousedown(\"right\")\ndrag(120,240,0,\"right\")\n", 1);
        require(moves == 0 && events.size() == 2, "Drag changed an already-held button."); balanced(MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_RIGHTUP);
        reset(); run("drag(140,250,30,\"right\")\n");
        require(position.x == 140 && position.y == 250 && moves >= 2 && events.size() == 2, "Timed drag failed."); balanced(MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_RIGHTUP);
        reset(); cancelOnDown = true; run("drag(140,250,60000,\"x2\")\nprint(missing)\n");
        require(position.x == 100 && position.y == 200 && events.size() == 2, "Cancelled drag reached its target or resumed."); balanced(MOUSEEVENTF_XDOWN, MOUSEEVENTF_XUP, XBUTTON2);
        reset(); failMove = true; run("drag(140,250,0)\n", 1); balanced(MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP);
        reset(); failClick = true; run("click(\"x1\")\n", 1);
        require(events.size() == 2, "Partial click was not released."); balanced(MOUSEEVENTF_XDOWN, MOUSEEVENTF_XUP, XBUTTON1);
        reset(); run("drag(140,250,60001)\n", 1);
        require(events.empty() && moves == 0, "Invalid drag performed input.");
        std::cout << "Simulated mouse runtime checks passed: dispatch, scope, movement, timed drag, repeated-down suppression, held-button protection, partial-input failure, and exit/error/cancellation cleanup. No real input sent.\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
