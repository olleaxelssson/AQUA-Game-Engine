#pragma once
// Screens over the picture: menus, settings and scores. Objects with the components Canvas, Image, Text, Button, Slider and
// Toggle make them, each inside its parent object. AQUA and Player give Interface the input and draw what it returns, see
// host/interface.hpp.
#include "component.hpp"
#include <array>
#include <optional>
namespace engine {
// One of those components while it lives.
struct Control {
    enum class Kind : uint8_t { Canvas, Image, Text, Button, Slider, Toggle, Entry, Count } kind;
    Component settings; // With a value for every field.
    std::string typed;  // Of an Entry.
    std::string said;   // Its text in the language of the player. Empty: as in settings.
    float value = 0;    // Of a Slider. 1: a Toggle that is on.
    int clicks = 0;     // That the component has not handled yet.
    bool changed = false;
    // Canvas: open is by its key or from the start, powered is by its channel, and closed hides it until that goes off.
    bool open = false, powered = false, closed = false;
    float seen = 0; // Of a Canvas with fade: how much of it shows now.
    float scrolled = 0, longer = 0; // Image with scroll, in units of the Canvas: how far, and how far it can go.
    bool loose = false; // Not of an object in the level. It belongs to the loose Canvas before it.
    explicit Control(const Component& full);
    float of(const char* field) const { return settings.values.at(field); }
    bool shown() const { return open || (powered && !closed); }
    float strength() const { return of("fade") > 0 ? seen : float(shown()); } // Of a Canvas. It also shows while it fades out.
};
// A loose one, for Behaviour::screen. The other fields have their defaults.
Control part(const char* type, std::string text, std::map<std::string, float> values);
inline std::vector<Control*> pointers(std::vector<Control>& parts) { // For Behaviour::screen.
    std::vector<Control*> out;
    for (auto& p : parts)
        out.push_back(&p);
    return out;
}
// While a level loads: only its Canvas with loading on, and all below it. Empty: it has none.
std::vector<std::pair<size_t, Control*>> loadingScreen(std::vector<std::pair<size_t, Control*>> all, const std::function<int(size_t)>& parent);
// The words of an Entry are in the kept numbers name.0, name.1 and on: a letter each, and 0 after the last one.
std::string keptWords(const std::map<std::string, float>& kept, const std::string& name);
std::optional<Control::Kind> controlKind(const std::string& component);
struct ScreenInput {
    float x = -1, y = -1; // The mouse, from the corner of the picture in pixels.
    bool down = false;
    int across = 0, along = 0;                        // 1 or -1 in the frame that a key for right, left, down or up goes down.
    bool accept = false, back = false, screen = false; // The same. screen: opens and closes each Canvas with a key.
    std::string typed = {};                            // Of the keyboard since the last frame, for an Entry. \b takes the last letter away.
    float wheel = 0;                                   // Of the mouse, in steps. More than 0 is up.
};
struct ScreenShape {
    enum class Kind : uint8_t { Box, Line, Picture, Text } kind;
    float x, y, w, h;
    Color color{1, 1, 1};
    float opacity = 1, size = 0; // Of the letters, of the corners of a box, or the width of a line.
    int align = 0;               // Text: 0 left, 1 middle, 2 right. Always in the middle of the height.
    std::string text;            // Or the file of a picture.
    std::array<float, 4> cut{};  // Only this part of the picture shows it: left, top, right, bottom.
};
class Interface {
  public:
    using Controls = std::vector<std::pair<size_t, Control*>>; // With their objects, in rising order.
    struct Place { // Of a control that shows, in pixels.
        size_t object;
        Control* control;
        float x, y, w, h, scale;
        std::array<float, 4> cut; // As ScreenShape::cut: the lists that it is in.
    };
    // Moves the focus and changes the controls, then gives the picture in the order to draw it.
    std::vector<ScreenShape> frame(const Controls& controls, const std::function<int(size_t)>& parent, const std::map<std::string, float>& kept,
                                   const ScreenInput& input, float width, float height);
    const std::vector<Place>& places() const { return shown; }
    bool menu() const { return bool(top); }        // A menu shows: free the mouse, and let the player stand still.
    bool closes() const { return top && closable; } // back closes it.
    bool typing() const { return top && focus && focus->kind == Control::Kind::Entry; } // Letters are for an Entry, not for keys of the game.
    size_t focused() const;                         // An object, or SIZE_MAX.

  private:
    std::vector<Place> shown;
    Control *top = nullptr, *focus = nullptr, *active = nullptr, *list = nullptr; // list: its bar moves with the mouse.
    float grab = 0; // Where the mouse holds the bar, in units of the Canvas.
    bool closable = false, wasDown = false;
    float lastX = -1, lastY = -1;
};
// All of them in a scene that does not play.
std::vector<std::pair<size_t, Control>> controlsOf(const Level& level);
// "{coins}" becomes the kept number, and "{setting.sound%}" becomes it in percent.
std::string fillText(const std::string& text, const std::map<std::string, float>& kept);
// Sliders with these names are settings of the player: setting.sound 0 to 1, setting.mouse .1 to 4, setting.view 50 to 110 degrees, setting.vibration 0 to 1.
bool hasSlider(const Level& level, const std::string& name);
} // namespace engine
