// Tests of the window with its input and clipboard. They run in a window station of their own, so the user does not see them, and their
// clipboard stays as it is.
#define UNICODE
#include "../host/window.hpp"
#include "check.hpp"
#include <windows.h>
#include <shlobj.h>
#include <atomic>
#include <functional>
namespace host = engine::host;
static host::MouseState mouse;
static void frame() {
    uint32_t width = 0, height = 0;
    host::processEvents(width, height, 0, &mouse);
    bgfx::touch(0), bgfx::frame();
}
static bool waitFor(const std::function<bool()>& done) { // The window answers on another thread.
    for (int i = 0; i < 500; i++) {
        frame();
        if (done())
            return true;
        Sleep(2);
    }
    return false;
}
static void clipboard() {
    CHECK(host::copiedText().empty())
    const std::string words = "one\ntwo \xc3\xa5 \xf0\x9f\x98\x80";
    host::copyText(words);
    CHECK(host::copiedText() == words)
    CHECK(OpenClipboard(nullptr)) // As another program sees it.
    const std::wstring seen = static_cast<const wchar_t*>(GlobalLock(GetClipboardData(CF_UNICODETEXT)));
    CloseClipboard();
    CHECK(seen.starts_with(L"one\r\ntwo \u00e5"))
    host::copyText("a\r\nb");
    CHECK(host::copiedText() == "a\nb")
    host::copyText("");
    CHECK(host::copiedText().empty())
}
static void drops() { // Two files from Explorer.
    const wchar_t names[] = L"C:\\one.glb\0C:\\two \u00e5.png\0";
    const HGLOBAL memory = GlobalAlloc(GHND, sizeof(DROPFILES) + sizeof(names));
    auto* drop = static_cast<DROPFILES*>(GlobalLock(memory));
    drop->pFiles = sizeof(DROPFILES), drop->fWide = TRUE;
    std::memcpy(drop + 1, names, sizeof(names));
    GlobalUnlock(memory);
    PostMessageW(HWND(host::window()), WM_DROPFILES, WPARAM(memory), 0);
    std::vector<std::string> got, now;
    uint32_t width = 0, height = 0;
    for (int i = 0; i < 500 && got.size() < 2; i++) {
        host::processEvents(width, height, 0, nullptr, &now);
        got.insert(got.end(), now.begin(), now.end());
        Sleep(2);
    }
    CHECK(got == std::vector<std::string>({"C:\\one.glb", "C:\\two \xc3\xa5.png"}))
}
static HCURSOR shapeAt(int place) { // What Windows shows when the mouse moves there.
    static HHOOK hook = nullptr;
    static std::atomic<HCURSOR> seen;
    const HWND window = HWND(host::window());
    hook = SetWindowsHookExW(WH_CALLWNDPROCRET, [](int code, WPARAM w, LPARAM l) {
        if (code >= 0 && reinterpret_cast<CWPRETSTRUCT*>(l)->message == WM_SETCURSOR)
            seen = GetCursor();
        return CallNextHookEx(nullptr, code, w, l);
    }, nullptr, GetWindowThreadProcessId(window, nullptr));
    CHECK(hook != nullptr)
    SendMessageW(window, WM_SETCURSOR, WPARAM(window), MAKELPARAM(place, WM_MOUSEMOVE));
    UnhookWindowsHookEx(hook);
    return seen;
}
static void cursors() {
    CHECK(shapeAt(HTCLIENT) == LoadCursor(nullptr, IDC_ARROW))
    for (auto [shape, name] : {std::pair{host::Cursor::Text, IDC_IBEAM}, {host::Cursor::ResizeWide, IDC_SIZEWE}, {host::Cursor::ResizeRising, IDC_SIZENESW}, {host::Cursor::Hand, IDC_HAND}}) {
        host::showCursor(shape);
        CHECK(waitFor([&] { return shapeAt(HTCLIENT) == LoadCursor(nullptr, name); }))
    }
    host::showCursor(host::Cursor::None);
    CHECK(waitFor([&] { return shapeAt(HTCLIENT) == nullptr; }))
    host::showCursor(host::Cursor::Text);
    CHECK(waitFor([&] { return shapeAt(HTCLIENT) == LoadCursor(nullptr, IDC_IBEAM); }) && shapeAt(HTLEFT) == LoadCursor(nullptr, IDC_SIZEWE))
    host::showCursor(host::Cursor::Arrow);
}
struct Program : host::App {
    int argc = 0, result = 0;
    const char* const* argv = nullptr;
    void init(int count, const char* const* words, uint32_t width, uint32_t height) override {
        argc = count, argv = words;
        SetThreadDesktop(GetThreadDesktop(GetWindowThreadProcessId(HWND(host::window()), nullptr))); // For the hook.
        bgfx::Init how;
        how.type = bgfx::RendererType::Noop, how.swapChain.nwh = host::window(), how.swapChain.width = width, how.swapChain.height = height;
        CHECK(bgfx::init(how))
    }
    bool update() override {
        result = runTests(argc, const_cast<char**>(argv), 1, {{"clipboard", clipboard}, {"drops", drops}, {"cursors", cursors}});
        return false;
    }
    int shutdown() override {
        bgfx::shutdown();
        return result;
    }
};
int main(int argc, char** argv) {
    const HWINSTA station = CreateWindowStationW(nullptr, 0, WINSTA_ALL_ACCESS, nullptr);
    if (!station || !SetProcessWindowStation(station))
        return std::cerr << "No window station\n", 1;
    const HDESK desktop = CreateDesktopW(L"Tests", nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    if (!desktop || !SetThreadDesktop(desktop))
        return std::cerr << "No desktop\n", 1;
    return host::run<Program>(argc, argv, "Tests");
}
