#pragma once
// The window of a program with its keys, mouse and controllers. Windows only, as is engine/audio.hpp.
// The first thread has the window and draws; App runs on a thread of its own, so that a slow step does not freeze the window.
#include <bgfx/bgfx.h>
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
namespace engine::host {
struct MouseButton {
    enum Enum { None, Left, Middle, Right, Count };
};
struct GamepadAxis {
    enum Enum { LeftX, LeftY, LeftZ, RightX, RightY, RightZ, Count }; // Z: the triggers, 0 to 255. The sticks: -32767 to 32767, up is negative.
};
struct Modifier {
    enum Enum { None = 0, LeftAlt = 1, RightAlt = 2, LeftCtrl = 4, RightCtrl = 8, LeftShift = 16, RightShift = 32, LeftMeta = 64, RightMeta = 128 };
};
struct Key {
    enum Enum {
        None, Esc, Return, Tab, Space, Backspace, Up, Down, Left, Right, Insert, Delete, Home, End, PageUp, PageDown, Print,
        Plus, Minus, LeftBracket, RightBracket, Semicolon, Quote, Comma, Period, Slash, Backslash, Tilde,
        F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
        NumPad0, NumPad1, NumPad2, NumPad3, NumPad4, NumPad5, NumPad6, NumPad7, NumPad8, NumPad9,
        Key0, Key1, Key2, Key3, Key4, Key5, Key6, Key7, Key8, Key9,
        KeyA, KeyB, KeyC, KeyD, KeyE, KeyF, KeyG, KeyH, KeyI, KeyJ, KeyK, KeyL, KeyM, KeyN, KeyO, KeyP, KeyQ, KeyR, KeyS, KeyT, KeyU, KeyV, KeyW, KeyX, KeyY, KeyZ,
        GamepadA, GamepadB, GamepadX, GamepadY, GamepadThumbL, GamepadThumbR, GamepadShoulderL, GamepadShoulderR,
        GamepadUp, GamepadDown, GamepadLeft, GamepadRight, GamepadBack, GamepadStart,
        Count
    };
};
struct MouseState {
    int32_t x = 0, y = 0, wheel = 0; // wheel only counts on.
    uint8_t buttons[MouseButton::Count]{};
};
struct App {
    virtual ~App() = default;
    virtual void init(int argc, const char* const* argv, uint32_t width, uint32_t height) = 0;
    virtual bool update() = 0; // Once for each picture. False: the program ends.
    virtual int shutdown() = 0;
};
// Opens the window, makes the App on its thread and returns what shutdown returned. Of the arguments it uses --screenshot <file>,
// --screenshot-frame <number> and --fixed-fps <number>.
int run(int argc, const char* const* argv, const char* title, std::unique_ptr<App> (*make)());
template <class T> int run(int argc, const char* const* argv, const char* title) {
    return run(argc, argv, title, []() -> std::unique_ptr<App> { return std::make_unique<T>(); });
}
// The rest is for the thread of the App.
// Takes the news of the window, and calls bgfx::reset for a new size or other flags. dropped: the files from Explorer, else empty.
// A key or button that goes down and up again since the last call does so in two calls, so that a slow picture does not lose it.
// True: the user wants to close the window. It stays open until update returns false, so call keepOpen to go on.
bool processEvents(uint32_t& width, uint32_t& height, uint32_t resetFlags, MouseState* mouse = nullptr, std::vector<std::string>* dropped = nullptr);
void keepOpen();
void restart(const std::string& arguments); // The next processEvents returns true, and the program starts again with these.
void* window(); // Its HWND.
void copyText(const std::string& text); // To the clipboard of Windows, for all programs.
std::string copiedText();               // Empty: no text is there.
void setWindowSize(uint32_t width, uint32_t height);
void setWindowTitle(const std::string& title);
enum class Cursor { None, Arrow, Text, Move, ResizeWide, ResizeHigh, ResizeRising, ResizeFalling, Hand, No }; // The two before Hand: in the direction of / and of \ .
void showCursor(Cursor shape); // Over the inside of the window.
void toggleFullscreen();
void lockMouse(bool lock);  // Hides it and keeps it in the middle. MouseState stands still then.
void mouseMoved(float& x, float& y); // While it is locked: since the last call, in parts of the window.
bool keyDown(Key::Enum key);
uint8_t modifiers(); // Of all keys that are down.
void setKey(Key::Enum key, uint8_t modifiers, bool down); // As if somebody pressed it.
void typeLetter(uint8_t length, const uint8_t letter[4]); // One letter in UTF-8.
const uint8_t* nextLetter(); // Four bytes, filled up with 0. Null: no more.
std::pair<int, int> stickOf(int x, int y, int dead); // Without the dead zone in the middle: 0 at its edge, 32767 at the end.
int32_t padAxis(int pad, GamepadAxis::Enum axis); // pad: 0 to 3.
void setPadAxis(int pad, GamepadAxis::Enum axis, int32_t value); // As if somebody moved it. Up is negative.
float fixedStep(); // Seconds, for tests that must do the same each time. 0: the real time.
class FrameClock {
    std::chrono::steady_clock::time_point last = std::chrono::steady_clock::now();
    double seconds = 0;

  public:
    void reset() { last = std::chrono::steady_clock::now(), seconds = 0; }
    void frame() {
        const auto now = std::chrono::steady_clock::now();
        seconds = fixedStep() > 0 ? fixedStep() : std::chrono::duration<double>(now - last).count();
        last = now;
    }
    double delta() const { return seconds; } // Seconds between the last two frames.
};
// --d3d11, --d3d12, --vk or --gl, and --amd, --intel, --nvidia or --sw. Without one: Count and BGFX_PCI_ID_NONE.
struct GraphicsArguments {
    bgfx::RendererType::Enum api = bgfx::RendererType::Count;
    uint16_t vendor = BGFX_PCI_ID_NONE;
    GraphicsArguments(int argc, const char* const* argv);
};
} // namespace engine::host
