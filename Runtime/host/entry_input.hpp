#pragma once
// Feeds engine::Actions from window.hpp. Call once for each frame, after processEvents. Without mouse, its buttons do nothing.
#include <engine/input.hpp>
#include "window.hpp"
#include <cstdlib>
#include <functional>
namespace engine {
// change: can set other buttons before the actions get them.
inline void readEntryInput(Actions& actions, const host::MouseState* mouse = nullptr, const std::function<void()>& change = nullptr) {
    using K = host::Key;
    using B = Button;
    struct Pair {
        B button;
        K::Enum key;
    };
    static constexpr Pair pairs[] = {
        {B::Esc, K::Esc}, {B::Enter, K::Return}, {B::Tab, K::Tab}, {B::Space, K::Space}, {B::Backspace, K::Backspace}, {B::F2, K::F2},
        {B::Up, K::Up}, {B::Down, K::Down}, {B::Left, K::Left}, {B::Right, K::Right}, {B::Insert, K::Insert},
        {B::Delete, K::Delete}, {B::Home, K::Home}, {B::End, K::End}, {B::PageUp, K::PageUp}, {B::PageDown, K::PageDown},
        {B::PadA, K::GamepadA}, {B::PadB, K::GamepadB}, {B::PadX, K::GamepadX}, {B::PadY, K::GamepadY},
        {B::PadThumbL, K::GamepadThumbL}, {B::PadThumbR, K::GamepadThumbR}, {B::PadShoulderL, K::GamepadShoulderL},
        {B::PadShoulderR, K::GamepadShoulderR}, {B::PadUp, K::GamepadUp}, {B::PadDown, K::GamepadDown},
        {B::PadLeft, K::GamepadLeft}, {B::PadRight, K::GamepadRight}, {B::PadBack, K::GamepadBack}, {B::PadStart, K::GamepadStart}};
    for (auto& p : pairs)
        actions.set(p.button, host::keyDown(p.key));
    static_assert(K::KeyZ - K::KeyA == 25 && K::Key9 - K::Key0 == 9);
    for (int i = 0; i < 26; i++)
        actions.set(B(int(B::A) + i), host::keyDown(K::Enum(K::KeyA + i)));
    for (int i = 0; i < 10; i++)
        actions.set(B(int(B::D0) + i), host::keyDown(K::Enum(K::Key0 + i)));
    auto mods = host::modifiers();
    using M = host::Modifier;
    actions.set(B::Shift, (mods & (M::LeftShift | M::RightShift)) != 0);
    actions.set(B::Ctrl, (mods & (M::LeftCtrl | M::RightCtrl)) != 0);
    actions.set(B::Alt, (mods & (M::LeftAlt | M::RightAlt)) != 0);
    if (mouse)
        for (auto [button, from] : {std::pair{B::MouseLeft, host::MouseButton::Left}, {B::MouseRight, host::MouseButton::Right}, {B::MouseMiddle, host::MouseButton::Middle}})
            actions.set(button, mouse->buttons[from] != 0);
    // The host removes the sticks' dead zones and reports up as negative. All controllers steer the same player.
    auto axis = [&](B button, host::GamepadAxis::Enum a, float full) {
        int most = 0;
        for (int i = 0; i < 4; i++)
            if (int v = host::padAxis(i, a); std::abs(v) > std::abs(most))
                most = v;
        actions.set(button, most / full);
    };
    using G = host::GamepadAxis;
    axis(B::PadLeftX, G::LeftX, 32767), axis(B::PadLeftY, G::LeftY, -32767);
    axis(B::PadRightX, G::RightX, 32767), axis(B::PadRightY, G::RightY, -32767);
    axis(B::PadTriggerL, G::LeftZ, 255), axis(B::PadTriggerR, G::RightZ, 255);
    if (change)
        change();
    actions.update();
}
} // namespace engine
