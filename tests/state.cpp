#include "state-shim.hpp"
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
std::array<SHORT, 256> states{};
HGLOBAL memory = nullptr;
bool opened = false, present = false, busy = false, cancelState = false, cancelClip = false;
int stateReads = 0, clipReads = 0, opens = 0, flipState = 0, revealClip = 0;
void require(bool valid, const char* message) { if (!valid) throw std::runtime_error(message); }
void reset() {
    if (memory) GlobalFree(memory);
    memory = nullptr; states.fill(0);
    opened = present = busy = cancelState = cancelClip = false;
    stateReads = clipReads = opens = flipState = revealClip = 0;
}
}
SHORT WINAPI simulatedGetAsyncKeyState(int key) {
    require(key > 0 && key < 256, "Invalid queried virtual key.");
    ++stateReads;
    if (cancelState) { cancelState = false; PostQuitMessage(0); }
    if (flipState && stateReads >= flipState) states[key] = static_cast<SHORT>(0x8000);
    return states[key];
}
BOOL WINAPI simulatedOpenClipboard(HWND) {
    ++opens;
    if (busy) { SetLastError(ERROR_ACCESS_DENIED); return FALSE; }
    require(!opened, "Clipboard opened twice."); opened = true; return TRUE;
}
BOOL WINAPI simulatedCloseClipboard() { require(opened, "Clipboard close without open."); opened = false; return TRUE; }
BOOL WINAPI simulatedEmptyClipboard() {
    require(opened, "Clipboard empty without open.");
    if (memory) GlobalFree(memory);
    memory = nullptr; present = false; return TRUE;
}
HANDLE WINAPI simulatedSetClipboardData(UINT format, HANDLE data) {
    require(opened && format == CF_UNICODETEXT && !memory, "Invalid clipboard write.");
    memory = static_cast<HGLOBAL>(data); present = true; return data;
}
HANDLE WINAPI simulatedGetClipboardData(UINT format) {
    require(opened && format == CF_UNICODETEXT, "Invalid clipboard read."); return memory;
}
BOOL WINAPI simulatedIsClipboardFormatAvailable(UINT format) {
    require(format == CF_UNICODETEXT, "Unexpected clipboard format."); ++clipReads;
    if (cancelClip) { cancelClip = false; PostQuitMessage(0); }
    if (revealClip && clipReads >= revealClip) present = true;
    return present;
}

int main() {
    auto file = std::filesystem::temp_directory_path() / (L"senda-state-sim-" + std::to_wstring(GetCurrentProcessId()) + L".senda");
    struct Cleanup { std::filesystem::path path; ~Cleanup() { reset(); std::error_code error; std::filesystem::remove(path, error); } } cleanup{file};
    try {
        auto run = [&](const std::string& source, int expected = 0) {
            { std::ofstream stream(file, std::ios::binary); stream << source; require(static_cast<bool>(stream), "Could not write script."); }
            std::wstring name = L"senda-state-tests", path = file.wstring(); wchar_t* args[]{name.data(), path.data()};
            require(sendaMain(2, args) == expected, "Unexpected script exit code.");
            require(!opened, "Script left the clipboard open.");
        };
        states[VK_F6] = 1;
        run("let pressed \"outer\"\ncall probe\nif pressed != \"outer\" {\nprint(missing)\n}\nfunction probe {\nkeystate(pressed,\"F6\")\nif pressed {\nprint(missing)\n}\nkeywait(\"F6\",\"up\",0)\n}\n");
        require(stateReads == 2, "Current-state query used the unreliable recently-pressed bit.");
        reset(); states[VK_XBUTTON2] = static_cast<SHORT>(0x8000);
        run("mousestate(pressed,\"XButton2\")\nif not pressed {\nprint(missing)\n}\nmousewait(\"x2\",\"down\",0)\n");
        reset(); flipState = 3; run("keywait(\"F7\",\"down\",1000)\n"); require(stateReads == 3, "Key wait did not poll transitions.");
        reset(); flipState = 3; run("mousewait(\"middle\",\"DOWN\",1000)\n"); require(stateReads == 3, "Mouse wait did not poll transitions.");
        reset(); run("keywait(\"F6\",\"down\",0)\n", 1); require(stateReads == 1, "Zero timeout did not perform one check.");
        reset(); cancelState = true; run("keywait(\"F6\",\"down\",3600000)\nprint(missing)\n");
        reset(); cancelState = true; run("mousewait(\"left\",\"down\",3600000)\nprint(missing)\n");
        reset(); run("clipboard(\"\xce\xa9\xf0\x9f\x98\x80\")\nclipread(text)\nif text != \"\xce\xa9\xf0\x9f\x98\x80\" {\nprint(missing)\n}\nclipboard(\"\")\nclipread(text)\nif text != \"\" {\nprint(missing)\n}\n");
        require(!present && !memory, "Clipboard clearing failed.");
        reset(); memory = senda::allocateClipboardText(L"later"); revealClip = 3;
        run("clipwait(1000)\nclipread(text)\nif text != \"later\" {\nprint(missing)\n}\n");
        require(opens == 1 && clipReads == 4, "Clipboard wait opened or read the clipboard.");
        reset(); present = true; run("clipwait(0)\n"); require(opens == 0, "Clipboard wait opened the clipboard.");
        reset(); run("clipwait(0)\n", 1); require(opens == 0, "Clipboard timeout opened the clipboard.");
        reset(); cancelClip = true; run("clipwait(3600000)\nprint(missing)\n");
        reset(); busy = true; run("clipread(text)\n", 1); require(opens == 10, "Clipboard busy retry policy changed.");
        reset(); busy = true;
        run("let text \"unchanged\"\ntry {\nclipread(text)\n}\ncatch problem {\nif text != \"unchanged\" {\nprint(missing)\n}\n}\nfinally {\nlet done true\n}\nif not done {\nprint(missing)\n}\n");
        require(opens == 10, "Caught clipboard failure did not preserve retry/close behavior.");
        reset(); run("try {\nkeywait(\"F6\",\"down\",0)\n}\ncatch problem {\nkeystate(pressed,\"F6\")\nif pressed {\nprint(missing)\n}\n}\n");
        reset(); run("keywait(\"F6\",\"down\",-1)\n", 1); require(stateReads == 0, "Invalid timeout queried input.");
        reset(); run("clipwait(-1)\n", 1); require(clipReads == 0, "Invalid timeout queried clipboard.");
        std::cout << "Simulated state/clipboard checks passed: scope, current-state bits, transitions, timeouts, cancellation, Unicode reads, clear, format availability, busy handling, and validation. No real clipboard or input state accessed.\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
