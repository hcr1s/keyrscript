#include "language.hpp"
#include "desktop.hpp"
#include "source.hpp"
#include "window.hpp"
#include "text.hpp"
#include <shellapi.h>
#include <objbase.h>
#include <atomic>
#include <algorithm>
#include <charconv>
#include <climits>
#include <cstdio>
#include <filesystem>
#include <exception>
#include <map>
#include <set>

namespace senda {
namespace {
std::atomic<bool> interrupted{false};
BOOL WINAPI consoleControl(DWORD event) {
    if (event != CTRL_C_EVENT && event != CTRL_BREAK_EVENT) return FALSE;
    interrupted.store(true);
    return TRUE;
}
enum class Flow { exit, breaking, continuing };
struct Return { std::string value; };
constexpr UINT trayMessage = WM_APP + 1;
constexpr UINT showTerminalCommand = 1;
constexpr UINT editScriptCommand = 2;
constexpr UINT exitScriptCommand = 3;
struct LauncherUi {
    std::wstring name;
    std::wstring path;
    std::wstring log;
    HWND terminal = nullptr;
    HWND edit = nullptr;
    bool active = false;
};
LauncherUi launcher;

LRESULT CALLBACK terminalWindow(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == WM_SIZE && launcher.edit) {
        MoveWindow(launcher.edit, 0, 0, LOWORD(lparam), HIWORD(lparam), TRUE);
        return 0;
    }
    if (message == WM_CLOSE) { ShowWindow(window, SW_HIDE); return 0; }
    return DefWindowProcW(window, message, wparam, lparam);
}

void showTerminal(HWND owner) {
    if (!launcher.terminal) {
        WNDCLASSW type{};
        type.lpfnWndProc = terminalWindow;
        type.hInstance = GetModuleHandleW(nullptr);
        type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        type.lpszClassName = L"SendaTerminalWindow";
        if (!RegisterClassW(&type) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
            MessageBoxW(owner, L"Cannot register the terminal window.", L"Senda", MB_OK | MB_ICONERROR);
            return;
        }
        auto title = L"Senda terminal - " + launcher.name;
        launcher.terminal = CreateWindowExW(0, type.lpszClassName, title.c_str(), WS_OVERLAPPEDWINDOW,
            CW_USEDEFAULT, CW_USEDEFAULT, 720, 420, nullptr, nullptr, type.hInstance, nullptr);
        if (!launcher.terminal) {
            MessageBoxW(owner, L"Cannot create the terminal window.", L"Senda", MB_OK | MB_ICONERROR);
            return;
        }
        launcher.edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
            0, 0, 700, 380, launcher.terminal, nullptr, type.hInstance, nullptr);
        if (!launcher.edit) {
            DestroyWindow(launcher.terminal);
            launcher.terminal = nullptr;
            MessageBoxW(owner, L"Cannot create the terminal output view.", L"Senda", MB_OK | MB_ICONERROR);
            return;
        }
        SendMessageW(launcher.edit, EM_LIMITTEXT, 65536, 0);
        SetWindowTextW(launcher.edit, launcher.log.c_str());
    }
    ShowWindow(launcher.terminal, SW_SHOW);
    ShowWindow(launcher.terminal, SW_RESTORE);
    SetForegroundWindow(launcher.terminal);
}

LRESULT CALLBACK messageWindow(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == trayMessage && wparam == 1 && lparam == WM_LBUTTONDBLCLK) {
        showTerminal(window);
        return 0;
    }
    if (message == WM_COMMAND && launcher.active) {
        if (LOWORD(wparam) == showTerminalCommand) showTerminal(window);
        else if (LOWORD(wparam) == editScriptCommand) {
            auto arguments = L"\"" + launcher.path + L"\"";
            if (reinterpret_cast<INT_PTR>(ShellExecuteW(window, L"open", L"notepad.exe", arguments.c_str(), nullptr, SW_SHOWNORMAL)) <= 32)
                MessageBoxW(window, L"Cannot open the script in Notepad.", L"Senda", MB_OK | MB_ICONERROR);
        } else if (LOWORD(wparam) == exitScriptCommand) PostQuitMessage(0);
        return 0;
    }
    if (message == trayMessage && wparam == 1 && (lparam == WM_RBUTTONUP || lparam == WM_CONTEXTMENU)) {
        HMENU menu = CreatePopupMenu();
        if (menu) {
            AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, launcher.name.c_str());
            AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
            AppendMenuW(menu, MF_STRING, showTerminalCommand, L"Show terminal");
            AppendMenuW(menu, MF_STRING, editScriptCommand, L"Edit script");
            AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
            AppendMenuW(menu, MF_STRING, exitScriptCommand, L"Exit Senda");
            POINT cursor{};
            GetCursorPos(&cursor);
            SetForegroundWindow(window);
            TrackPopupMenu(menu, TPM_RIGHTBUTTON, cursor.x, cursor.y, 0, window, nullptr);
            DestroyMenu(menu);
            PostMessageW(window, WM_NULL, 0, 0);
        }
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

void output(const std::string& text, bool error = false) {
    if (launcher.active) {
        auto line = wide(text + "\r\n");
        launcher.log += line;
        if (launcher.log.size() > 65536) {
            launcher.log.erase(0, launcher.log.size() - 65536);
            if (launcher.edit) SetWindowTextW(launcher.edit, launcher.log.c_str());
        } else if (launcher.edit) {
            SendMessageW(launcher.edit, EM_SETSEL, static_cast<WPARAM>(-1), static_cast<LPARAM>(-1));
            SendMessageW(launcher.edit, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(line.c_str()));
        }
    }
    HANDLE handle = GetStdHandle(error ? STD_ERROR_HANDLE : STD_OUTPUT_HANDLE);
    if (!handle || handle == INVALID_HANDLE_VALUE) {
        try { auto value = wide(text + "\n"); OutputDebugStringW(value.c_str()); } catch (...) {}
        return;
    }
    DWORD mode = 0;
    if (GetConsoleMode(handle, &mode)) {
        auto value = wide(text + "\n");
        size_t offset = 0;
        while (offset < value.size()) {
            DWORD written = 0;
            DWORD count = static_cast<DWORD>(std::min<size_t>(value.size() - offset, 16384));
            if (!WriteConsoleW(handle, value.data() + offset, count, &written, nullptr) || !written)
                throw std::runtime_error("Cannot write console output.");
            offset += written;
        }
    } else {
        FILE* file = error ? stderr : stdout;
        if (fwrite(text.data(), 1, text.size(), file) != text.size() || fputc('\n', file) == EOF || fflush(file) == EOF)
            throw std::runtime_error("Cannot write output.");
    }
}

class Host {
    const std::vector<Statement>& script;
    const std::filesystem::path entryPath;
    const std::vector<std::string> scriptArguments;
    HWND window = nullptr;
    std::map<int, const Statement*> hotkeys;
    std::map<std::string, const Statement*> functions;
    struct Timer { const Statement* function; int period; ULONGLONG due; uint64_t generation; };
    std::map<std::string, Timer> timers;
    uint64_t timerGeneration = 0;
    std::map<std::string, std::string> globals;
    std::vector<std::map<std::string, std::string>> locals;
    std::set<uint16_t> held;
    std::set<MouseButton> heldMouse;
    NOTIFYICONDATAW tray{};
    bool busy = true;
    unsigned steps = 0;

    void pump() {
        if (interrupted.load()) throw Flow::exit;
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) throw Flow::exit;
            if (message.message == WM_HOTKEY && message.hwnd == window) {
                auto found = hotkeys.find(static_cast<int>(message.wParam));
                if (found != hotkeys.end()) {
                    const auto& statement = *found->second;
                    if (statement.body.size() == 1 && statement.body[0].command == "exit") throw Flow::exit;
                    if (!busy) {
                        busy = true;
                        auto keys = parseChord(statement.arguments[0], statement.line);
                        ULONGLONG deadline = GetTickCount64() + 5000;
                        while (std::any_of(keys.begin(), keys.end(), [](auto key) { return (GetAsyncKeyState(key) & 0x8000) != 0; })) {
                            if (GetTickCount64() >= deadline) throw Error(statement.line, "Hotkey keys were not released within five seconds.", statement.source);
                            wait(10);
                        }
                        execute(statement.body);
                        busy = false;
                    }
                }
            } else {
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
            if (interrupted.load()) throw Flow::exit;
        }
        if (!busy) dispatchTimer();
    }

    void setTimer(const std::string& name, int period, int line) {
        const auto key = lower(name);
        auto function = functions.find(key);
        if (function == functions.end() || function->second->arguments.size() != 1)
            throw Error(line, "Timer callback must name a function with no parameters.");
        if (period == 0) { timers.erase(key); return; }
        if (!timers.contains(key) && timers.size() >= 256) throw Error(line, "At most 256 timers may be active.");
        timers.insert_or_assign(key, Timer{function->second, period, GetTickCount64() + static_cast<unsigned>(period < 0 ? -period : period), ++timerGeneration});
    }

    void dispatchTimer() {
        auto selected = timers.end();
        const auto now = GetTickCount64();
        for (auto timer = timers.begin(); timer != timers.end(); ++timer)
            if (timer->second.due <= now && (selected == timers.end() || timer->second.due < selected->second.due)) selected = timer;
        if (selected == timers.end()) return;
        const auto name = selected->first;
        const auto timer = selected->second;
        if (timer.period < 0) timers.erase(selected);
        busy = true;
        struct ResetBusy { bool& busy; ~ResetBusy() { busy = false; } } reset{busy};
        invoke(*timer.function, {name}, timer.function->line);
        auto current = timers.find(name);
        if (timer.period > 0 && current != timers.end() && current->second.generation == timer.generation)
            current->second.due = GetTickCount64() + static_cast<unsigned>(timer.period);
    }

    void checkpoint() {
        if (interrupted.load()) throw Flow::exit;
        if (++steps % 256 == 0) { pump(); Sleep(1); }
    }

    void wait(int milliseconds) {
        ULONGLONG deadline = GetTickCount64() + static_cast<unsigned>(milliseconds);
        do {
            pump();
            auto now = GetTickCount64();
            if (now >= deadline) return;
            DWORD delay = static_cast<DWORD>(std::min<ULONGLONG>(deadline - now, 10));
            if (MsgWaitForMultipleObjectsEx(0, nullptr, delay, QS_ALLINPUT, MWMO_INPUTAVAILABLE) == WAIT_FAILED)
                throw std::runtime_error("Cannot wait for Windows messages.");
        } while (true);
    }

    void waitFor(const std::function<bool()>& ready, int timeout, int line, const char* message) {
        const auto deadline = GetTickCount64() + static_cast<unsigned>(timeout);
        for (;;) {
            pump();
            if (ready()) return;
            auto now = GetTickCount64();
            if (now >= deadline) throw Error(line, message);
            wait(static_cast<int>(std::min<ULONGLONG>(10, deadline - now)));
        }
    }

    void windowWait(const std::string& command, const WindowTarget& selector, int timeout, int line) {
        const auto deadline = GetTickCount64() + static_cast<unsigned>(timeout);
        HWND target = nullptr;
        if (command == "winactivate") {
            pump();
            target = findWindow(selector);
            if (!target) throw Error(line, "No matching visible window to activate.");
            if (IsIconic(target)) ShowWindowAsync(target, SW_RESTORE);
            SetForegroundWindow(target);
        }
        for (;;) {
            pump();
            bool ready;
            if (command == "winactivate") {
                if (!IsWindow(target)) throw Error(line, "Target window closed during activation.");
                ready = GetForegroundWindow() == target && IsWindowVisible(target) && !IsIconic(target);
            } else if (command == "winwaitactive") ready = matchesWindow(GetForegroundWindow(), selector);
            else ready = (findWindow(selector) != nullptr) == (command == "winwait");
            if (ready) return;
            auto now = GetTickCount64();
            if (now >= deadline) throw Error(line, command == "winactivate"
                ? "Window activation timed out; Windows may have denied foreground access."
                : "Window wait timed out.");
            wait(static_cast<int>(std::min<ULONGLONG>(20, deadline - now)));
        }
    }

    void dragTo(int x, int y, int milliseconds, MouseButton button, int line) {
        pump();
        if (heldMouse.contains(button)) throw Error(line, "Cannot drag with a mouse button already held by this script.");
        const auto start = cursorPosition();
        heldMouse.insert(button);
        sendMouseButton(button, true);
        const auto began = GetTickCount64();
        while (milliseconds > 0) {
            auto elapsed = std::min<ULONGLONG>(GetTickCount64() - began, static_cast<unsigned>(milliseconds));
            if (elapsed == static_cast<unsigned>(milliseconds)) break;
            int nextX = static_cast<int>(start.x + (static_cast<int64_t>(x) - start.x) * static_cast<int64_t>(elapsed) / milliseconds);
            int nextY = static_cast<int>(start.y + (static_cast<int64_t>(y) - start.y) * static_cast<int64_t>(elapsed) / milliseconds);
            moveCursor(nextX, nextY);
            wait(static_cast<int>(std::min<ULONGLONG>(10, milliseconds - elapsed)));
        }
        moveCursor(x, y);
        sendMouseButton(button, false);
        heldMouse.erase(button);
    }

    std::string read(const std::string& name, int line) const {
        auto key = lower(name);
        if (!locals.empty()) {
            auto local = locals.back().find(key);
            if (local != locals.back().end()) return local->second;
        }
        auto global = globals.find(key);
        if (global != globals.end()) return global->second;
        throw Error(line, "Unknown variable '" + name + "'.");
    }

    void assign(const std::string& name, std::string value) {
        (locals.empty() ? globals : locals.back())[lower(name)] = std::move(value);
    }

    std::string resolve(const std::string& value, ArgumentKind kind, int line) const {
        if (kind == ArgumentKind::variable) return read(value, line);
        return interpolate(value, kind == ArgumentKind::formatted, line,
            [&](const auto& name) { return read(name, line); });
    }
    bool compare(const Statement& statement) const {
        return condition(statement.expression, statement.line,
            [&](const auto& value, ArgumentKind kind) { return resolve(value, kind, statement.line); },
            [&] { return getClipboardText(window); });
    }

    bool loopBody(const Statement& statement) {
        checkpoint();
        try { execute(statement.body); }
        catch (Flow flow) {
            if (flow == Flow::breaking) return false;
            if (flow != Flow::continuing) throw;
        }
        return true;
    }

    std::string invoke(const Statement& function, const std::vector<std::string>& arguments, int line) {
        if (locals.size() >= 64) throw Error(line, "Function call depth cannot exceed 64.");
        std::map<std::string, std::string> scope;
        for (size_t i = 1; i < arguments.size(); ++i) scope.emplace(lower(function.arguments[i]), arguments[i]);
        locals.push_back(std::move(scope));
        struct PopScope { decltype(locals)& stack; ~PopScope() { stack.pop_back(); } } pop{locals};
        try { execute(function.body); }
        catch (Return& returned) { return std::move(returned.value); }
        return {};
    }

    void executeTry(const Statement& statement) {
        std::exception_ptr pending;
        try {
            try { execute(statement.body); }
            catch (const Error& error) {
                if (statement.errorName.empty()) throw;
                assign(statement.errorName, error.what());
                execute(statement.otherwise);
            }
        } catch (Flow flow) {
            // Stopping a script must not enter potentially unbounded cleanup code.
            if (flow == Flow::exit) throw;
            pending = std::current_exception();
        } catch (...) { pending = std::current_exception(); }
        execute(statement.finalizer);
        if (pending) std::rethrow_exception(pending);
    }

    void execute(const std::vector<Statement>& statements) {
        for (const auto& statement : statements) {
            checkpoint();
            try {
                const auto& command = statement.command;
                const bool textCommand = findTextCommand(command) != nullptr;
                auto args = statement.arguments;
                if (command == "function" || command == "hotkey") continue;
                if (command != "calc" && statement.expression.empty()) {
                    size_t first = command == "mousepos" ? 2 :
                        command == "let" || command == "call" || command == "winfind" || command == "winactive" ||
                        command == "keystate" || command == "mousestate" || command == "clipread" || textCommand ||
                        command == "argcount" || command == "arg" || command == "scriptpath" || command == "scriptdir" ||
                        command == "workdir" || command == "envget" || command == "envexists" ? 1 : 0;
                    for (size_t i = first; i < args.size(); ++i)
                        args[i] = resolve(args[i], statement.argumentKinds[i], statement.line);
                }
                if (command == "let") assign(args[0], args[1]);
                else if (command == "try") executeTry(statement);
                else if (command == "throw") throw Error(statement.line, args[0], statement.source);
                else if (command == "settimer") setTimer(args[0], integer(args[1], statement.line, -3600000, 3600000), statement.line);
                else if (textCommand) assign(args[0], evaluateText(command, args, statement.line));
                else if (command == "argcount") assign(args[0], std::to_string(scriptArguments.size()));
                else if (command == "arg") {
                    auto index = integer(args[1], statement.line, 1, INT_MAX);
                    if (static_cast<size_t>(index) > scriptArguments.size()) throw Error(statement.line, "Script argument index is out of range.");
                    assign(args[0], scriptArguments[index - 1]);
                } else if (command == "scriptpath") assign(args[0], utf8(entryPath.wstring()));
                else if (command == "scriptdir") assign(args[0], utf8(entryPath.parent_path().wstring()));
                else if (command == "workdir") assign(args[0], utf8(std::filesystem::current_path().wstring()));
                else if (command == "setworkdir") {
                    if (args[0].empty() || args[0].find('\0') != std::string::npos) throw Error(statement.line, "Working directory must be a nonempty path without NUL.");
                    std::filesystem::current_path(std::filesystem::path(wide(args[0])));
                } else if (command == "envget" || command == "envexists") {
                    auto value = getEnvironment(args[1]);
                    assign(args[0], command == "envget" ? value.value_or("") : value ? "true" : "false");
                } else if (command == "envset") setEnvironment(args[0], args[1]);
                else if (command == "envdelete") setEnvironment(args[0], std::nullopt);
                else if (command == "calc") assign(args[0], arithmetic(args[1], statement.line, [&](const auto& name) { return read(name, statement.line); }));
                else if (command == "print") output(args[0]);
                else if (command == "exit") throw Flow::exit;
                else if (command == "return") throw Return{args.empty() ? std::string{} : args[0]};
                else if (command == "break") throw Flow::breaking;
                else if (command == "continue") throw Flow::continuing;
                else if (command == "send") sendText(args[0]);
                else if (command == "key") sendChord(parseChord(args[0], statement.line), held);
                else if (command == "keydown") {
                    auto key = parseKey(args[0], statement.line);
                    if (held.insert(key).second) sendKey(key, true);
                } else if (command == "keyup") {
                    auto key = parseKey(args[0], statement.line);
                    sendKey(key, false);
                    held.erase(key);
                } else if (command == "sleep") wait(integer(args[0], statement.line, 0, 3600000));
                else if (command == "click") {
                    auto button = args.empty() ? MouseButton::left : parseMouseButton(args[0], statement.line);
                    if (heldMouse.contains(button)) throw Error(statement.line, "Cannot click a mouse button already held by this script.");
                    click(button);
                } else if (command == "mousedown" || command == "mouseup") {
                    auto button = parseMouseButton(args[0], statement.line);
                    if (command == "mousedown") {
                        if (heldMouse.insert(button).second) sendMouseButton(button, true);
                    } else {
                        sendMouseButton(button, false);
                        heldMouse.erase(button);
                    }
                } else if (command == "scroll" || command == "scrollx") {
                    scroll(integer(args[0], statement.line, -10000, 10000), command == "scrollx");
                } else if (command == "moverel") {
                    moveCursorBy(integer(args[0], statement.line, -32768, 32767), integer(args[1], statement.line, -32768, 32767));
                } else if (command == "mousepos") {
                    auto point = cursorPosition();
                    assign(args[0], std::to_string(point.x));
                    assign(args[1], std::to_string(point.y));
                } else if (command == "drag") {
                    auto x = integer(args[0], statement.line, -32768, 32767);
                    auto y = integer(args[1], statement.line, -32768, 32767);
                    auto duration = integer(args[2], statement.line, 0, 60000);
                    auto button = args.size() == 4 ? parseMouseButton(args[3], statement.line) : MouseButton::left;
                    dragTo(x, y, duration, button, statement.line);
                }
                else if (command == "move") moveCursor(integer(args[0], statement.line, -32768, 32767), integer(args[1], statement.line, -32768, 32767));
                else if (command == "clipboard") setClipboardText(window, args[0]);
                else if (command == "clipread") assign(args[0], getClipboardText(window));
                else if (command == "clipwait") {
                    auto timeout = integer(args[0], statement.line, 0, 3600000);
                    waitFor([] { return IsClipboardFormatAvailable(CF_UNICODETEXT) != 0; }, timeout, statement.line, "Clipboard text wait timed out.");
                } else if (command == "keystate" || command == "mousestate") {
                    auto key = command == "keystate" ? parseKey(args[1], statement.line) : static_cast<uint16_t>(parseMouseButton(args[1], statement.line));
                    assign(args[0], (GetAsyncKeyState(key) & 0x8000) != 0 ? "true" : "false");
                } else if (command == "keywait" || command == "mousewait") {
                    auto key = command == "keywait" ? parseKey(args[0], statement.line) : static_cast<uint16_t>(parseMouseButton(args[0], statement.line));
                    auto down = parseDownState(args[1], statement.line);
                    auto timeout = integer(args[2], statement.line, 0, 3600000);
                    waitFor([&] { return ((GetAsyncKeyState(key) & 0x8000) != 0) == down; }, timeout, statement.line, "Input state wait timed out.");
                }
                else if (command == "winfind" || command == "winactive") {
                    auto selector = parseWindowTarget(args[1], statement.line);
                    assign(args[0], command == "winfind"
                        ? std::to_string(reinterpret_cast<uintptr_t>(findWindow(selector)))
                        : matchesWindow(GetForegroundWindow(), selector) ? "true" : "false");
                } else if (command == "winactivate" || command == "winwait" || command == "winwaitactive" || command == "winwaitclose") {
                    auto timeout = integer(args[1], statement.line, 0, 3600000);
                    windowWait(command, parseWindowTarget(args[0], statement.line), timeout, statement.line);
                }
                else if (command == "run") {
                    if (args[0].find('\0') != std::string::npos) throw std::runtime_error("Launch target cannot contain NUL.");
                    auto target = wide(args[0]);
                    auto result = reinterpret_cast<INT_PTR>(ShellExecuteW(window, nullptr, target.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
                    if (result <= 32) throw std::runtime_error("Cannot open launch target (Windows error " + std::to_string(result) + ").");
                } else if (command == "repeat") {
                    int count = integer(args[0], statement.line, 0, 10000);
                    for (int i = 0; i < count; ++i) if (!loopBody(statement)) break;
                } else if (command == "while") {
                    while (compare(statement)) if (!loopBody(statement)) break;
                } else if (command == "if") {
                    if (compare(statement)) execute(statement.body);
                    else if (statement.hasOtherwise) execute(statement.otherwise);
                } else if (command == "call") {
                    const auto& function = *functions.at(lower(args[0]));
                    auto result = invoke(function, args, statement.line);
                    if (!statement.destination.empty()) assign(statement.destination, std::move(result));
                }
            } catch (const Error& error) {
                if (!error.source.empty()) throw;
                throw Error(error.line, error.detail, statement.source);
            } catch (const std::exception& error) { throw Error(statement.line, error.what(), statement.source); }
        }
    }

public:
    explicit Host(const std::vector<Statement>& source, bool launch, const std::filesystem::path& path,
        std::vector<std::string> arguments) : script(source), entryPath(path), scriptArguments(std::move(arguments)) {
        for (const auto& statement : script)
            if (statement.command == "function") functions.emplace(lower(statement.arguments[0]), &statement);
        WNDCLASSW type{};
        type.lpfnWndProc = messageWindow;
        type.hInstance = GetModuleHandleW(nullptr);
        type.lpszClassName = L"SendaMessageWindow";
        if (!RegisterClassW(&type) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
            throw std::runtime_error("Cannot register Windows message window.");
        window = CreateWindowExW(0, type.lpszClassName, L"Senda", 0, 0, 0, 0, 0, nullptr, nullptr, type.hInstance, nullptr);
        if (!window) throw std::runtime_error("Cannot create Windows message window.");
        if (launch) {
            launcher.name = path.filename().wstring();
            launcher.path = std::filesystem::absolute(path).wstring();
            tray.cbSize = sizeof(tray);
            tray.hWnd = window;
            tray.uID = 1;
            tray.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
            tray.uCallbackMessage = trayMessage;
            tray.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
            auto tip = launcher.name + L" - Senda";
            wcsncpy_s(tray.szTip, tip.c_str(), _TRUNCATE);
            if (!Shell_NotifyIconW(NIM_ADD, &tray)) {
                DestroyWindow(window);
                throw std::runtime_error("Cannot create Senda tray icon.");
            }
            launcher.active = true;
        }
    }
    ~Host() {
        if (tray.cbSize) Shell_NotifyIconW(NIM_DELETE, &tray);
        if (launcher.terminal) DestroyWindow(launcher.terminal);
        launcher = {};
        for (const auto& [id, statement] : hotkeys) UnregisterHotKey(window, id);
        for (auto key : held) try { sendKey(key, false); } catch (...) {}
        for (auto button : heldMouse) try { sendMouseButton(button, false); } catch (...) {}
        DestroyWindow(window);
    }
    int run() {
        interrupted.store(false);
        if (!SetConsoleCtrlHandler(consoleControl, TRUE)) throw std::runtime_error("Cannot install console stop handler.");
        struct HandlerCleanup { ~HandlerCleanup() { SetConsoleCtrlHandler(consoleControl, FALSE); } } cleanup;
        if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)))
            throw std::runtime_error("Cannot initialize Windows shell services.");
        struct ComCleanup { ~ComCleanup() { CoUninitialize(); } } comCleanup;
        try {
            int id = 1;
            for (const auto& statement : script) {
                if (statement.command != "hotkey") continue;
                auto keys = parseChord(statement.arguments[0], statement.line);
                if (!RegisterHotKey(window, id, hotkeyModifiers(keys) | MOD_NOREPEAT, keys.back()))
                    throw Error(statement.line, "Hotkey could not be registered (in use or invalid).", statement.source);
                hotkeys.emplace(id++, &statement);
            }
            execute(script);
            busy = false;
            while (!hotkeys.empty() || !timers.empty()) wait(10);
        } catch (Flow flow) {
            if (flow != Flow::exit) throw std::runtime_error("Unexpected control flow.");
        }
        return interrupted.load() ? 130 : 0;
    }
};
}
}

int sendaMain(int argc, wchar_t** argv) {
    using namespace senda;
    constexpr auto usage = "Usage: senda [--] <file.senda> [arguments...] | --check <file.senda> | --launch <file.senda> [arguments...]";
    bool launch = argc >= 2 && std::wstring(argv[1]) == L"--launch";
    try {
        if (argc == 2 && (std::wstring(argv[1]) == L"--help" || std::wstring(argv[1]) == L"-h")) { output(usage); return 0; }
        if (argc < 2) throw std::runtime_error(usage);
        const std::wstring mode = argv[1];
        bool check = mode == L"--check";
        if (check && argc != 3) throw std::runtime_error("Expected exactly one script path after --check.");
        const int fileIndex = (check || launch || mode == L"--") ? 2 : 1;
        if (argc <= fileIndex) throw std::runtime_error("Expected a script path.");
        if (fileIndex == 1 && mode.starts_with(L"--")) throw std::runtime_error(usage);
        const auto path = std::filesystem::absolute(std::filesystem::path(argv[fileIndex])).lexically_normal();
        auto script = loadScript(path);
        if (check) { output("Syntax OK"); return 0; }
        std::vector<std::string> arguments;
        for (int i = fileIndex + 1; i < argc; ++i) arguments.push_back(utf8(argv[i]));
        return Host(script, launch, path, std::move(arguments)).run();
    } catch (const std::exception& error) {
        if (launch) {
            try { MessageBoxW(nullptr, wide(error.what()).c_str(), L"Senda script error", MB_OK | MB_ICONERROR); } catch (...) {}
        } else try { output(error.what(), true); } catch (...) {}
        return 1;
    }
}

#ifdef SENDA_GUI
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    int count = 0;
    wchar_t** args = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!args) return 1;
    int result = sendaMain(count, args);
    LocalFree(args);
    return result;
}
#else
int wmain(int argc, wchar_t** argv) { return sendaMain(argc, argv); }
#endif
