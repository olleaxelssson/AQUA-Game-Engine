#define UNICODE
#include "window.hpp"
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <xinput.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <string_view>
#include <thread>
#include <vector>
namespace engine::host {
namespace {
constexpr uint32_t startWidth = 1280, startHeight = 720;
enum : UINT { setTitle = WM_APP + 1, setSize, setFull, setLock, setShape, finished };
constexpr UINT_PTR drawTimer = 1;

struct Event {
    enum Kind : uint8_t { Size, Move, Look, Button, Press, Letter, Axis, Drop, Leave, Close } kind;
    int a = 0, b = 0, c = 0;
    std::string text{};
};
std::mutex lock; // For news.
std::vector<Event> news;
HWND hwnd = nullptr;
void tell(Event e) {
    std::lock_guard guard(lock);
    if ((e.kind == Event::Move || e.kind == Event::Size) && !news.empty() && news.back().kind == e.kind)
        news.back() = std::move(e); // Only the last one counts.
    else
        news.push_back(std::move(e));
}
std::wstring wide(std::string_view s) {
    std::wstring out(size_t(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0)), 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), out.data(), int(out.size()));
    return out;
}
std::string narrow(std::wstring_view s) {
    std::string out(size_t(WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0, nullptr, nullptr)), 0);
    WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), out.data(), int(out.size()), nullptr, nullptr);
    return out;
}

// --- The thread of the window.
Key::Enum keyOf(WPARAM code) {
    static const auto all = [] {
        std::array<uint8_t, 256> t{};
        for (auto [code, key] : std::initializer_list<std::pair<int, Key::Enum>>{
                 {VK_ESCAPE, Key::Esc}, {VK_RETURN, Key::Return}, {VK_TAB, Key::Tab}, {VK_SPACE, Key::Space}, {VK_BACK, Key::Backspace},
                 {VK_UP, Key::Up}, {VK_DOWN, Key::Down}, {VK_LEFT, Key::Left}, {VK_RIGHT, Key::Right}, {VK_INSERT, Key::Insert}, {VK_DELETE, Key::Delete},
                 {VK_HOME, Key::Home}, {VK_END, Key::End}, {VK_PRIOR, Key::PageUp}, {VK_NEXT, Key::PageDown}, {VK_SNAPSHOT, Key::Print},
                 {VK_OEM_PLUS, Key::Plus}, {VK_ADD, Key::Plus}, {VK_OEM_MINUS, Key::Minus}, {VK_SUBTRACT, Key::Minus},
                 {VK_OEM_4, Key::LeftBracket}, {VK_OEM_6, Key::RightBracket}, {VK_OEM_1, Key::Semicolon}, {VK_OEM_7, Key::Quote},
                 {VK_OEM_COMMA, Key::Comma}, {VK_OEM_PERIOD, Key::Period}, {VK_DECIMAL, Key::Period}, {VK_OEM_2, Key::Slash}, {VK_DIVIDE, Key::Slash},
                 {VK_OEM_5, Key::Backslash}, {VK_OEM_3, Key::Tilde}})
            t[size_t(code)] = uint8_t(key);
        for (int i = 0; i < 12; i++)
            t[size_t(VK_F1 + i)] = uint8_t(Key::F1 + i);
        for (int i = 0; i < 10; i++)
            t[size_t(VK_NUMPAD0 + i)] = uint8_t(Key::NumPad0 + i), t[size_t('0' + i)] = uint8_t(Key::Key0 + i);
        for (int i = 0; i < 26; i++)
            t[size_t('A' + i)] = uint8_t(Key::KeyA + i);
        return t;
    }();
    return Key::Enum(all[code & 255]);
}
int heldModifiers() {
    int out = 0;
    for (auto [code, bit] : {std::pair{VK_LMENU, Modifier::LeftAlt}, {VK_RMENU, Modifier::RightAlt}, {VK_LCONTROL, Modifier::LeftCtrl}, {VK_RCONTROL, Modifier::RightCtrl},
                             {VK_LSHIFT, Modifier::LeftShift}, {VK_RSHIFT, Modifier::RightShift}, {VK_LWIN, Modifier::LeftMeta}, {VK_RWIN, Modifier::RightMeta}})
        out |= GetKeyState(code) < 0 ? bit : 0;
    return out;
}
// Controllers, 60 times in a second. The file of Windows is loaded by hand, as a computer without it must also start.
class Pads {
    using GetState = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
    GetState get = nullptr;
    XINPUT_GAMEPAD last[XUSER_MAX_COUNT]{};
    ULONGLONG asked[XUSER_MAX_COUNT]{};

  public:
    Pads() {
        for (auto* name : {L"xinput1_4.dll", L"xinput9_1_0.dll"})
            if (!get)
                if (auto file = LoadLibraryExW(name, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32))
                    get = reinterpret_cast<GetState>(GetProcAddress(file, "XInputGetState"));
    }
    void poll() {
        const auto now = GetTickCount64();
        for (DWORD i = 0; get && i < XUSER_MAX_COUNT; i++) {
            if (now < asked[i])
                continue;
            asked[i] = now + 16;
            XINPUT_STATE state{};
            if (get(i, &state) != ERROR_SUCCESS)
                state = {}, asked[i] = now + 1000; // To ask for one that is not there is slow. One that goes away lets go of all.
            const auto &a = last[i], &b = state.Gamepad;
            static constexpr std::pair<WORD, Key::Enum> keys[]{
                {XINPUT_GAMEPAD_DPAD_UP, Key::GamepadUp}, {XINPUT_GAMEPAD_DPAD_DOWN, Key::GamepadDown}, {XINPUT_GAMEPAD_DPAD_LEFT, Key::GamepadLeft},
                {XINPUT_GAMEPAD_DPAD_RIGHT, Key::GamepadRight}, {XINPUT_GAMEPAD_START, Key::GamepadStart}, {XINPUT_GAMEPAD_BACK, Key::GamepadBack},
                {XINPUT_GAMEPAD_LEFT_THUMB, Key::GamepadThumbL}, {XINPUT_GAMEPAD_RIGHT_THUMB, Key::GamepadThumbR}, {XINPUT_GAMEPAD_LEFT_SHOULDER, Key::GamepadShoulderL},
                {XINPUT_GAMEPAD_RIGHT_SHOULDER, Key::GamepadShoulderR}, {XINPUT_GAMEPAD_A, Key::GamepadA}, {XINPUT_GAMEPAD_B, Key::GamepadB},
                {XINPUT_GAMEPAD_X, Key::GamepadX}, {XINPUT_GAMEPAD_Y, Key::GamepadY}};
            for (auto [bit, key] : keys)
                if ((a.wButtons ^ b.wButtons) & bit)
                    tell({Event::Press, key, 0, (b.wButtons & bit) != 0});
            auto axis = [&](GamepadAxis::Enum which, int was, int is, int dead, int way) {
                if (was != is)
                    tell({Event::Axis, int(i), which, std::abs(is) > dead ? std::clamp(is * way, -32767, 32767) : 0});
            };
            auto stick = [&](GamepadAxis::Enum x, GamepadAxis::Enum y, int wasX, int wasY, int isX, int isY, int dead) {
                const auto was = stickOf(wasX, wasY, dead), is = stickOf(isX, isY, dead);
                axis(x, was.first, is.first, 0, 1), axis(y, was.second, is.second, 0, -1);
            };
            stick(GamepadAxis::LeftX, GamepadAxis::LeftY, a.sThumbLX, a.sThumbLY, b.sThumbLX, b.sThumbLY, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
            stick(GamepadAxis::RightX, GamepadAxis::RightY, a.sThumbRX, a.sThumbRY, b.sThumbRX, b.sThumbRY, XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE);
            axis(GamepadAxis::LeftZ, a.bLeftTrigger, b.bLeftTrigger, XINPUT_GAMEPAD_TRIGGER_THRESHOLD, 1), axis(GamepadAxis::RightZ, a.bRightTrigger, b.bRightTrigger, XINPUT_GAMEPAD_TRIGGER_THRESHOLD, 1);
            last[i] = b;
        }
    }
};
struct Frame { // What the window remembers.
    int turned = 0, notches = 0, held = 0; // Of the wheel, and the buttons that are down.
    wchar_t half = 0;                      // The first part of a letter that comes in two.
    bool locked = false, done = false;
    HCURSOR cursor = LoadCursor(nullptr, IDC_ARROW);
    WINDOWPLACEMENT before{sizeof(WINDOWPLACEMENT)}; // Full screen.
} frame;
// From Yave, to_windows_cursor_icon and Window::set_cursor_shape (yave/window/Win32Window.cpp), MIT, (c) 2016-2026 Gregoire Angerand.
// See Docs/Borrowed-code.md.
HCURSOR cursorOf(Cursor shape) {
    auto* name = IDC_ARROW;
    switch (shape) {
    case Cursor::None: return nullptr;
    case Cursor::Text: name = IDC_IBEAM; break;
    case Cursor::Move: name = IDC_SIZEALL; break;
    case Cursor::ResizeWide: name = IDC_SIZEWE; break;
    case Cursor::ResizeHigh: name = IDC_SIZENS; break;
    case Cursor::ResizeRising: name = IDC_SIZENESW; break;
    case Cursor::ResizeFalling: name = IDC_SIZENWSE; break;
    case Cursor::Hand: name = IDC_HAND; break;
    case Cursor::No: name = IDC_NO; break;
    default: break;
    }
    return LoadCursor(nullptr, name);
}
POINT middle() {
    RECT r{};
    GetClientRect(hwnd, &r);
    return {r.right / 2, r.bottom / 2};
}
void toMiddle() {
    auto p = middle();
    ClientToScreen(hwnd, &p);
    SetCursorPos(p.x, p.y);
}
void fullscreen() {
    const auto style = GetWindowLongW(hwnd, GWL_STYLE);
    MONITORINFO screen{sizeof(screen)};
    if (style & WS_OVERLAPPEDWINDOW) {
        if (!GetWindowPlacement(hwnd, &frame.before) || !GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &screen))
            return;
        SetWindowLongW(hwnd, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
        const auto& r = screen.rcMonitor;
        SetWindowPos(hwnd, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    } else {
        SetWindowLongW(hwnd, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(hwnd, &frame.before);
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
}
LRESULT CALLBACK message(HWND w, UINT id, WPARAM wp, LPARAM lp) {
    auto button = [&](MouseButton::Enum b, bool down) {
        frame.held = down ? frame.held | 1 << b : frame.held & ~(1 << b);
        frame.held ? void(SetCapture(w)) : void(ReleaseCapture()); // It is also seen when it goes up outside.
        if (!frame.locked)
            tell({Event::Move, GET_X_LPARAM(lp), GET_Y_LPARAM(lp), frame.notches});
        tell({Event::Button, b, down});
        return LRESULT(0);
    };
    switch (id) {
    case WM_CLOSE:
        tell({Event::Close});
        return 0; // The App decides.
    case WM_SIZE:
        tell({Event::Size, LOWORD(lp), HIWORD(lp)});
        return 0;
    case WM_GETMINMAXINFO:
        reinterpret_cast<MINMAXINFO*>(lp)->ptMinTrackSize = {320, 240};
        return 0;
    case WM_ENTERSIZEMOVE: // Windows keeps this thread while the user moves the edge, so a timer draws.
        SetTimer(w, drawTimer, USER_TIMER_MINIMUM, nullptr);
        return 0;
    case WM_EXITSIZEMOVE:
        KillTimer(w, drawTimer);
        return 0;
    case WM_TIMER:
        if (wp == drawTimer)
            bgfx::renderFrame();
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_KILLFOCUS:
        frame.held = 0;
        tell({Event::Leave});
        break;
    case WM_SYSCOMMAND:
        if ((wp & 0xfff0) == SC_KEYMENU && lp != ' ') // Alt alone would stop the program until the next key. Alt+Space has the menu.
            return 0;
        break;
    case WM_MENUCHAR:
        return MAKELRESULT(0, MNC_CLOSE); // No sound for Alt with a key.
    case WM_MOUSEMOVE: {
        POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        if (!frame.locked)
            tell({Event::Move, p.x, p.y, frame.notches});
        else if (const auto m = middle(); p.x != m.x || p.y != m.y)
            tell({Event::Look, p.x - m.x, p.y - m.y}), toMiddle();
        return 0;
    }
    case WM_MOUSEWHEEL: {
        POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        ScreenToClient(w, &p);
        frame.turned += GET_WHEEL_DELTA_WPARAM(wp); // Fine wheels send parts of a notch.
        frame.notches += frame.turned / WHEEL_DELTA, frame.turned %= WHEEL_DELTA;
        tell({Event::Move, p.x, p.y, frame.notches});
        return 0;
    }
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
        return button(MouseButton::Left, id == WM_LBUTTONDOWN);
    case WM_MBUTTONDOWN:
    case WM_MBUTTONUP:
        return button(MouseButton::Middle, id == WM_MBUTTONDOWN);
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
        return button(MouseButton::Right, id == WM_RBUTTONDOWN);
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYUP: {
        const auto key = keyOf(wp);
        const bool down = id == WM_KEYDOWN || id == WM_SYSKEYDOWN;
        if (key == Key::Print && !down) // Windows only tells when it goes up.
            tell({Event::Press, key, heldModifiers(), true});
        tell({Event::Press, key, heldModifiers(), down});
        break;
    }
    case WM_CHAR: {
        const auto c = wchar_t(wp);
        if (IS_HIGH_SURROGATE(c))
            frame.half = c;
        else if (!IS_LOW_SURROGATE(c))
            tell({Event::Letter, 0, 0, 0, narrow({&c, 1})});
        else if (const wchar_t both[]{std::exchange(frame.half, wchar_t(0)), c}; both[0])
            tell({Event::Letter, 0, 0, 0, narrow({both, 2})});
        return 0;
    }
    case WM_DROPFILES: {
        // From Godot, DropTargetWindows::handle_hdrop_format (platform/windows/drop_target_windows.cpp), MIT, (c) 2014-present Godot Engine
        // contributors, (c) 2007-2014 Juan Linietsky, Ariel Manzur. See Docs/Borrowed-code.md.
        const auto drop = HDROP(wp);
        const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
        for (UINT i = 0; i < count; i++) {
            std::wstring name(DragQueryFileW(drop, i, nullptr, 0), 0);
            if (DragQueryFileW(drop, i, name.data(), UINT(name.size() + 1)))
                tell({Event::Drop, 0, 0, 0, narrow(name)});
        }
        DragFinish(drop);
        return 0;
    }
    case WM_SETCURSOR:
        if (LOWORD(lp) != HTCLIENT)
            break; // Windows has the shapes for the edge.
        SetCursor(frame.cursor);
        return 1;
    case setShape: {
        frame.cursor = cursorOf(Cursor(wp));
        POINT p{};
        RECT r{};
        GetClientRect(w, &r);
        if (GetCursorPos(&p) && (frame.held || WindowFromPoint(p) == w) && ScreenToClient(w, &p) && (frame.held || PtInRect(&r, p)))
            SetCursor(frame.cursor); // Else Windows asks when the mouse comes back.
        return 0;
    }
    case setTitle: {
        std::unique_ptr<std::wstring> text(reinterpret_cast<std::wstring*>(lp));
        SetWindowTextW(w, text->c_str());
        return 0;
    }
    case setSize: {
        if (IsZoomed(w) || IsIconic(w))
            ShowWindow(w, SW_RESTORE);
        RECT r{0, 0, LONG(wp), LONG(lp)};
        AdjustWindowRect(&r, DWORD(GetWindowLongW(w, GWL_STYLE)), FALSE);
        SetWindowPos(w, nullptr, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case setFull:
        fullscreen();
        return 0;
    case setLock:
        if (std::exchange(frame.locked, wp != 0) != (wp != 0))
            toMiddle(), ShowCursor(!frame.locked);
        return 0;
    case finished:
        frame.done = true;
        return 0;
    }
    return DefWindowProcW(w, id, wp, lp);
}

// --- The thread of the App.
struct Held {
    bool down;
    uint8_t modifiers;
};
struct Seen {
    std::array<Held, Key::Count> keys{};
    std::deque<std::array<uint8_t, 4>> letters;
    std::array<uint8_t, 4> letter{};
    int32_t axes[XUSER_MAX_COUNT][GamepadAxis::Count]{};
    MouseState mouse;
    uint32_t width = startWidth, height = startHeight, flags = 0;
    float lookX = 0, lookY = 0, step = 0;
    bool known = false, closing = false, locked = false; // known: flags has those of the program.
    std::string again;
} seen;
const char* option(int argc, const char* const* argv, std::string_view name) { // What comes behind it. Null: it is not there.
    for (int i = 1; i + 1 < argc; i++)
        if (argv[i] == name)
            return argv[i + 1];
    return nullptr;
}
int work(int argc, const char* const* argv, std::unique_ptr<App> (*make)()) {
    const char* picture = option(argc, argv, "--screenshot");
    const char* when = option(argc, argv, "--screenshot-frame");
    const int last = !picture ? 0 : when ? std::atoi(when) : 60;
    const char* rate = option(argc, argv, "--fixed-fps");
    if (const int fps = rate ? std::atoi(rate) : picture ? 60 : 0; fps > 0)
        seen.step = 1.f / float(fps);
    auto app = make();
    app->init(argc, argv, startWidth, startHeight);
    bgfx::frame();
    for (int n = 1; app->update(); n++) {
        if (picture && n == last)
            bgfx::requestScreenShot(BGFX_INVALID_HANDLE, picture);
        if (picture && n >= last + 3)
            break;
    }
    return app->shutdown();
}
} // namespace

bool processEvents(uint32_t& width, uint32_t& height, uint32_t resetFlags, MouseState* mouse, std::vector<std::string>* dropped) {
    std::vector<Event> now;
    {
        std::lock_guard guard(lock);
        now.swap(news);
    }
    const auto old = std::pair{seen.width, seen.height};
    if (dropped)
        dropped->clear();
    std::array<bool, Key::Count> turned{};
    std::array<bool, MouseButton::Count> clicked{};
    for (size_t i = 0; i < now.size(); i++) {
        auto& e = now[i];
        // The second change waits for the next call, with all that came after it. Also a move after a click: the click was here.
        if ((e.kind == Event::Press && turned[size_t(e.a)] && keyDown(Key::Enum(e.a)) != (e.c != 0)) || (e.kind == Event::Button && clicked[size_t(e.a)]) ||
            (e.kind == Event::Move && std::ranges::count(clicked, true) && (e.a != seen.mouse.x || e.b != seen.mouse.y))) {
            std::lock_guard guard(lock);
            news.insert(news.begin(), std::make_move_iterator(now.begin() + std::ptrdiff_t(i)), std::make_move_iterator(now.end()));
            break;
        }
        switch (e.kind) {
        case Event::Size:
            seen.width = uint32_t(e.a), seen.height = uint32_t(e.b);
            break;
        case Event::Move:
            seen.mouse.x = e.a, seen.mouse.y = e.b, seen.mouse.wheel = e.c;
            break;
        case Event::Look:
            seen.lookX += float(e.a) / float(std::max(seen.width, 1u)), seen.lookY += float(e.b) / float(std::max(seen.height, 1u));
            break;
        case Event::Button:
            seen.mouse.buttons[e.a] = uint8_t(e.b), clicked[size_t(e.a)] = true;
            break;
        case Event::Press:
            turned[size_t(e.a)] |= keyDown(Key::Enum(e.a)) != (e.c != 0);
            setKey(Key::Enum(e.a), uint8_t(e.b), e.c != 0);
            break;
        case Event::Letter:
            typeLetter(uint8_t(e.text.size()), reinterpret_cast<const uint8_t*>(e.text.data()));
            break;
        case Event::Axis:
            seen.axes[e.a][e.b] = e.c;
            break;
        case Event::Drop:
            if (dropped)
                dropped->push_back(std::move(e.text));
            break;
        case Event::Leave: // It does not hear when they go up.
            seen.keys = {};
            std::ranges::fill(seen.mouse.buttons, uint8_t(0));
            break;
        case Event::Close:
            seen.closing = true;
            break;
        }
    }
    width = seen.width, height = seen.height;
    if (mouse)
        *mouse = seen.mouse;
    if (!std::exchange(seen.known, true))
        seen.flags = resetFlags; // As in bgfx::init.
    // A minimized window has no size, and keeps its pictures.
    if (width && height && (old != std::pair{width, height} || seen.flags != resetFlags)) {
        seen.flags = resetFlags;
        bgfx::SwapChain chain;
        chain.width = width, chain.height = height, chain.nwh = hwnd;
        bgfx::reset(resetFlags, &chain);
    }
    return seen.closing;
}
void keepOpen() { seen.closing = false; }
void restart(const std::string& arguments) { seen.again = arguments, seen.closing = true; }
void* window() { return hwnd; }
// Posted, not sent: the thread of the window can be waiting for a picture of this one.
// From Godot, DisplayServerWindows::clipboard_set and clipboard_get (platform/windows/display_server_windows.cpp), MIT,
// (c) 2014-present Godot Engine contributors, (c) 2007-2014 Juan Linietsky, Ariel Manzur. See Docs/Borrowed-code.md.
void copyText(const std::string& text) {
    std::wstring lines; // Other programs want both characters at the end of a line.
    for (wchar_t c : wide(text)) {
        if (c == L'\n' && !lines.ends_with(L'\r'))
            lines += L'\r';
        lines += c;
    }
    if (!OpenClipboard(hwnd))
        return;
    EmptyClipboard();
    const size_t bytes = (lines.size() + 1) * sizeof(wchar_t);
    if (HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes)) {
        std::memcpy(GlobalLock(memory), lines.c_str(), bytes);
        GlobalUnlock(memory);
        if (!SetClipboardData(CF_UNICODETEXT, memory))
            GlobalFree(memory); // Else it belongs to Windows.
    }
    CloseClipboard();
}
std::string copiedText() {
    std::string out;
    if (!OpenClipboard(hwnd))
        return out;
    if (HANDLE memory = GetClipboardData(CF_UNICODETEXT)) // Windows makes it from other kinds of text.
        if (auto* text = static_cast<const wchar_t*>(GlobalLock(memory))) {
            out = narrow({text, wcsnlen(text, GlobalSize(memory) / sizeof(wchar_t))});
            GlobalUnlock(memory);
        }
    CloseClipboard();
    for (size_t at = 0; (at = out.find("\r\n", at)) != out.npos;)
        out.erase(at, 1);
    return out;
}
void setWindowSize(uint32_t width, uint32_t height) { PostMessageW(hwnd, setSize, width, LPARAM(height)); }
void setWindowTitle(const std::string& title) {
    static std::string last; // Programs set it in each frame.
    if (title == last)
        return;
    auto text = std::make_unique<std::wstring>(wide(title));
    if (PostMessageW(hwnd, setTitle, 0, LPARAM(text.get())))
        text.release(), last = title;
}
void showCursor(Cursor shape) {
    static Cursor last = Cursor::Arrow; // Programs set it in each frame.
    if (std::exchange(last, shape) != shape)
        PostMessageW(hwnd, setShape, WPARAM(shape), 0);
}
void toggleFullscreen() { PostMessageW(hwnd, setFull, 0, 0); }
void lockMouse(bool lock) {
    if (std::exchange(seen.locked, lock) == lock)
        return;
    seen.lookX = seen.lookY = 0;
    PostMessageW(hwnd, setLock, lock, 0);
}
void mouseMoved(float& x, float& y) { x = std::exchange(seen.lookX, 0.f), y = std::exchange(seen.lookY, 0.f); }
bool keyDown(Key::Enum key) { return seen.keys[size_t(key)].down; }
uint8_t modifiers() {
    uint8_t out = 0;
    for (auto& k : seen.keys)
        out |= k.modifiers;
    return out;
}
void setKey(Key::Enum key, uint8_t modifiers, bool down) { seen.keys[size_t(key)] = {down, uint8_t(down ? modifiers : 0)}; }
void typeLetter(uint8_t length, const uint8_t letter[4]) {
    if (!length || length > 4)
        return;
    if (seen.letters.size() == 256) // Nobody reads them.
        seen.letters.pop_front();
    std::memcpy(seen.letters.emplace_back().data(), letter, length);
}
const uint8_t* nextLetter() {
    if (seen.letters.empty())
        return nullptr;
    seen.letter = seen.letters.front();
    seen.letters.pop_front();
    return seen.letter.data();
}
// From Isetta, InputModule::DeadZoneOptimize (Input/InputModule.cpp), MIT, (c) 2018 The-Engine-Process. See Docs/Borrowed-code.md.
std::pair<int, int> stickOf(int x, int y, int dead) {
    const float length = std::hypot(float(x), float(y));
    if (length <= float(dead))
        return {};
    const float part = (length - float(dead)) / float(32767 - dead) * 32767 / length;
    return {std::clamp(int(float(x) * part), -32767, 32767), std::clamp(int(float(y) * part), -32767, 32767)};
}
int32_t padAxis(int pad, GamepadAxis::Enum axis) { return seen.axes[pad][axis]; }
void setPadAxis(int pad, GamepadAxis::Enum axis, int32_t value) { seen.axes[pad][axis] = value; }
float fixedStep() { return seen.step; }

GraphicsArguments::GraphicsArguments(int argc, const char* const* argv) {
    static constexpr std::pair<std::string_view, bgfx::RendererType::Enum> apis[]{{"--d3d11", bgfx::RendererType::Direct3D11}, {"--d3d12", bgfx::RendererType::Direct3D12},
                                                                                 {"--vk", bgfx::RendererType::Vulkan}, {"--gl", bgfx::RendererType::OpenGL}};
    static constexpr std::pair<std::string_view, uint16_t> vendors[]{{"--amd", BGFX_PCI_ID_AMD}, {"--intel", BGFX_PCI_ID_INTEL}, {"--nvidia", BGFX_PCI_ID_NVIDIA}, {"--sw", BGFX_PCI_ID_SOFTWARE_RASTERIZER}};
    for (int i = 1; i < argc; i++) {
        for (auto [name, value] : apis)
            if (argv[i] == name)
                api = value;
        for (auto [name, value] : vendors)
            if (argv[i] == name)
                vendor = value;
    }
}

int run(int argc, const char* const* argv, const char* title, std::unique_ptr<App> (*make)()) {
    WNDCLASSEXW kind{sizeof(kind)};
    kind.lpfnWndProc = message;
    kind.hInstance = GetModuleHandleW(nullptr);
    kind.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    kind.hCursor = LoadCursor(nullptr, IDC_ARROW);
    kind.lpszClassName = L"AQUA";
    RegisterClassExW(&kind);
    RECT r{0, 0, startWidth, startHeight};
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    hwnd = CreateWindowExW(WS_EX_ACCEPTFILES, kind.lpszClassName, wide(title).c_str(), WS_OVERLAPPEDWINDOW, 0, 0, r.right - r.left, r.bottom - r.top, nullptr, nullptr, kind.hInstance, nullptr);
    if (!hwnd) {
        MessageBoxW(nullptr, L"Windows cannot open a window for this program.", wide(title).c_str(), MB_ICONERROR);
        return 1;
    }
    ShowWindow(hwnd, SW_SHOWNORMAL);
    bgfx::renderFrame(); // Before bgfx::init: this is the thread that draws.
    int result = 0;
    std::thread app([&] {
        result = work(argc, argv, make);
        PostMessageW(hwnd, finished, 0, 0);
    });
    Pads pads;
    while (!frame.done) {
        if (bgfx::renderFrame(16) == bgfx::RenderFrame::NoContext) // Not longer: the window must answer while the App loads.
            Sleep(1);
        pads.poll();
        for (MSG m; PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE);)
            TranslateMessage(&m), DispatchMessageW(&m);
    }
    while (bgfx::renderFrame() != bgfx::RenderFrame::NoContext)
        ;
    app.join();
    DestroyWindow(hwnd);
    if (!seen.again.empty()) { // A new program: a window keeps the graphics API that it had.
        wchar_t file[32768]{};
        GetModuleFileNameW(nullptr, file, DWORD(std::size(file)));
        std::wstring command = L"\"" + std::wstring(file) + L"\" " + wide(seen.again);
        STARTUPINFOW how{sizeof(how)};
        PROCESS_INFORMATION started{};
        if (CreateProcessW(file, command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &how, &started))
            CloseHandle(started.hThread), CloseHandle(started.hProcess);
    }
    return result;
}
} // namespace engine::host
