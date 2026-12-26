#include <engine/input.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>
namespace engine {
namespace {
struct Name {
    const char *id, *label;
};
constexpr Name names[] = {
    {"None", ""}, {"Esc", "Esc"}, {"Enter", "Enter"}, {"Tab", "Tab"}, {"Space", "Space"}, {"Backspace", "Backspace"},
    {"Up", "Up"}, {"Down", "Down"}, {"Left", "Left"}, {"Right", "Right"}, {"Insert", "Insert"}, {"Delete", "Delete"},
    {"Home", "Home"}, {"End", "End"}, {"PageUp", "Page Up"}, {"PageDown", "Page Down"}, {"Shift", "Shift"}, {"Ctrl", "Ctrl"},
    {"Alt", "Alt"}, {"0", "0"}, {"1", "1"}, {"2", "2"}, {"3", "3"}, {"4", "4"}, {"5", "5"}, {"6", "6"}, {"7", "7"}, {"8", "8"},
    {"9", "9"}, {"A", "A"}, {"B", "B"}, {"C", "C"}, {"D", "D"}, {"E", "E"}, {"F", "F"}, {"G", "G"}, {"H", "H"}, {"I", "I"},
    {"J", "J"}, {"K", "K"}, {"L", "L"}, {"M", "M"}, {"N", "N"}, {"O", "O"}, {"P", "P"}, {"Q", "Q"}, {"R", "R"}, {"S", "S"},
    {"T", "T"}, {"U", "U"}, {"V", "V"}, {"W", "W"}, {"X", "X"}, {"Y", "Y"}, {"Z", "Z"}, {"F2", "F2"},
    {"MouseLeft", "Left mouse button"}, {"MouseRight", "Right mouse button"}, {"MouseMiddle", "Middle mouse button"}, {"PadA", "A"}, {"PadB", "B"},
    {"PadX", "X"}, {"PadY", "Y"}, {"PadThumbL", "Left stick press"}, {"PadThumbR", "Right stick press"},
    {"PadShoulderL", "LB"}, {"PadShoulderR", "RB"}, {"PadUp", "D-pad up"}, {"PadDown", "D-pad down"},
    {"PadLeft", "D-pad left"}, {"PadRight", "D-pad right"}, {"PadBack", "Back"}, {"PadStart", "Start"},
    {"PadLeftX", "Left stick"}, {"PadLeftY", "Left stick"}, {"PadRightX", "Right stick"}, {"PadRightY", "Right stick"},
    {"PadTriggerL", "LT"}, {"PadTriggerR", "RT"}};
static_assert(std::size(names) == size_t(Button::Count));
bool onPad(Button b) { return b >= Button::PadA; }
bool analog(Button b) { return b >= Button::PadLeftX; }
} // namespace
Actions::Actions(const std::string& defaults) : actions(parse(defaults, "default controls")) {}
Actions::Table Actions::parse(const std::string& text, const std::string& source) {
    Table out;
    std::istringstream lines(text);
    int number = 0;
    for (std::string line; std::getline(lines, line);) {
        ++number;
        auto fail = [&](const std::string& what) {
            throw std::runtime_error(source + " line " + std::to_string(number) + ": " + what);
        };
        std::istringstream words(line.substr(0, line.find('#')));
        std::string name;
        if (!(words >> name))
            continue;
        auto [it, fresh] = out.try_emplace(name);
        if (!fresh)
            fail(name + " is here twice");
        for (std::string word; words >> word;) {
            float scale = 1;
            if (auto colon = word.find(':'); colon != word.npos) {
                auto amount = word.substr(colon + 1);
                size_t used = 0;
                try {
                    scale = std::stof(amount, &used);
                } catch (const std::exception&) {
                }
                if (!used || used != amount.size() || !(std::abs(scale) >= .01f && std::abs(scale) <= 1))
                    fail("use a strength from 0.01 to 1, or -0.01 to -1: " + word);
                word.resize(colon);
            }
            auto key = std::find_if(std::begin(names) + 1, std::end(names), [&](auto& n) { return word == n.id; });
            if (key == std::end(names))
                fail("unknown key " + word);
            it->second.bindings.push_back({Button(key - std::begin(names)), scale});
        }
        if (it->second.bindings.empty())
            fail(name + " has no key");
    }
    return out;
}
void Actions::load(const std::filesystem::path& file) {
    if (!std::filesystem::exists(file))
        return;
    std::ifstream f(file);
    std::stringstream text;
    text << f.rdbuf();
    if (!f)
        throw std::runtime_error("Cannot read " + file.filename().string());
    auto changes = parse(text.str(), file.filename().string());
    for (auto& [name, action] : changes)
        if (!actions.contains(name))
            throw std::runtime_error(file.filename().string() + ": there is no action named " + name);
    for (auto& [name, action] : changes)
        actions[name].bindings = std::move(action.bindings);
}
void Actions::set(Button button, float value) {
    state[size_t(button)] = std::isfinite(value) ? std::clamp(value, -1.f, 1.f) : 0;
}
void Actions::update() {
    fresh = Button::None;
    for (size_t i = 1; i < size_t(Button::Count); i++) {
        if (std::abs(state[i]) > .3f && std::abs(last[i]) <= .3f) {
            pad = onPad(Button(i));
            if (!analog(Button(i)))
                fresh = Button(i);
        }
        last[i] = state[i];
    }
    for (auto& [name, a] : actions) {
        float more = 0, less = 0, stick = 0;
        for (auto& b : a.bindings) {
            float v = state[size_t(b.button)] * b.scale;
            if (analog(b.button))
                stick = std::abs(v) > std::abs(stick) ? v : stick;
            else
                more = std::max(more, v), less = std::max(less, -v);
        }
        a.value = more != less ? more - less : more > 0 ? 0 : stick;
        a.before = std::exchange(a.down, std::abs(a.value) >= .5f);
    }
}
const Actions::Action& Actions::find(const std::string& action) const {
    auto it = actions.find(action);
    if (it == actions.end())
        throw std::out_of_range("No action named " + action);
    return it->second;
}
float Actions::value(const std::string& action) const { return find(action).value; }
bool Actions::down(const std::string& action) const { return find(action).down; }
bool Actions::pressed(const std::string& action) const { return find(action).down && !find(action).before; }
bool Actions::released(const std::string& action) const { return !find(action).down && find(action).before; }
std::string Actions::label(const std::string& action, int direction) const {
    for (auto& b : find(action).bindings)
        if (onPad(b.button) == pad && (b.scale * direction > 0 || (analog(b.button) && b.button < Button::PadTriggerL)))
            return names[size_t(b.button)].label;
    return {};
}
void Actions::bind(const std::string& action, int direction, Button button) {
    if (button == Button::None || button >= Button::Count || analog(button))
        throw std::invalid_argument("Use a key or a button for " + action);
    auto& list = const_cast<Action&>(find(action)).bindings;
    std::erase_if(list, [&](auto& b) { return onPad(b.button) == onPad(button) && !analog(b.button) && b.scale * direction > 0; });
    std::erase_if(list, [&](auto& b) { return b.button == button; }); // Not both ways at once.
    list.insert(list.begin(), {button, direction < 0 ? -1.f : 1.f}); // First, so that label shows it before a stick.
}
std::string Actions::text() const {
    std::ostringstream out;
    for (auto& [name, action] : actions) {
        out << name;
        for (auto& b : action.bindings) {
            out << " " << names[size_t(b.button)].id;
            if (b.scale != 1)
                out << ":" << b.scale;
        }
        out << "\n";
    }
    return out.str();
}
} // namespace engine
