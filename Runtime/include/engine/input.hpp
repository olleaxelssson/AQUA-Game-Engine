#pragma once
// Named actions bound to keys and controller buttons. The host reports raw state with set(), then calls update() once
// for each frame. The engine reads no devices itself; hosts on the bgfx entry layer use Runtime/host/entry_input.hpp.
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>
namespace engine {
// Names for binding text, in this order: see input.cpp. Letters and digits are their own names.
enum class Button : uint8_t {
    None, Esc, Enter, Tab, Space, Backspace, Up, Down, Left, Right, Insert, Delete, Home, End, PageUp, PageDown,
    Shift, Ctrl, Alt, D0, D1, D2, D3, D4, D5, D6, D7, D8, D9,
    A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z, F2, MouseLeft, MouseRight, MouseMiddle,
    PadA, PadB, PadX, PadY, PadThumbL, PadThumbR, PadShoulderL, PadShoulderR, PadUp, PadDown, PadLeft, PadRight, PadBack,
    PadStart,
    // Analog: sticks from -1 to 1 (right and up are positive), triggers from 0 to 1.
    PadLeftX, PadLeftY, PadRightX, PadRightY, PadTriggerL, PadTriggerR, Count
};
class Actions {
  public:
    // One action for each line: a name, then its bindings. "Key:-1" pushes the other way. # starts a comment.
    //     jump    Space PadA
    //     steer   D Right A:-1 Left:-1 PadLeftX
    explicit Actions(const std::string& defaults);
    // Replaces the bindings of the actions named in the file. Does nothing without a file. Throws with the line number
    // and changes nothing when the file has an error or an action that the game does not have.
    void load(const std::filesystem::path& file);

    void set(Button button, float value);
    void update();
    // -1 to 1. Opposite keys cancel out. A stick or trigger counts when no key does.
    float value(const std::string& action) const;
    bool down(const std::string& action) const;     // Pushed at least half, in either direction.
    bool pressed(const std::string& action) const;  // Went down in the last update.
    bool released(const std::string& action) const; // Came up in the last update.

    bool gamepad() const { return pad; } // The device that was used last.
    // The name on the key or button for a direction of the action, on the device used last. Empty if it has none there.
    std::string label(const std::string& action, int direction = 1) const;

    // For a menu where players choose their own keys. Save text() to a file for load.
    Button pushed() const { return fresh; } // The key or button that went down in the last update. None for sticks and triggers.
    // The only key, or controller button, for this direction of the action. Sticks and the other device stay.
    void bind(const std::string& action, int direction, Button button);
    std::string text() const;

  private:
    struct Binding {
        Button button;
        float scale;
    };
    struct Action {
        std::vector<Binding> bindings;
        float value = 0;
        bool down = false, before = false;
    };
    using Table = std::map<std::string, Action>;
    static Table parse(const std::string& text, const std::string& source);
    const Action& find(const std::string& action) const;
    Table actions;
    float state[size_t(Button::Count)]{}, last[size_t(Button::Count)]{};
    bool pad = false;
    Button fresh = Button::None;
};
} // namespace engine
