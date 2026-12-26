#pragma once
// Feeds engine::Actions from the bgfx example host. Call once for each frame, after entry::processEvents. Without mouse, its buttons do nothing.
#include <engine/input.hpp>
#include <entry/entry.h>
#include <entry/input.h>
#include <cstdlib>
#include <functional>
namespace engine {
// change: can set other buttons before the actions get them.
inline void readEntryInput(Actions& actions, const entry::MouseState* mouse = nullptr, const std::function<void()>& change = nullptr) {
    using K = entry::Key;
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
        actions.set(p.button, inputGetKeyState(p.key));
    static_assert(K::KeyZ - K::KeyA == 25 && K::Key9 - K::Key0 == 9);
    for (int i = 0; i < 26; i++)
        actions.set(B(int(B::A) + i), inputGetKeyState(K::Enum(K::KeyA + i)));
    for (int i = 0; i < 10; i++)
        actions.set(B(int(B::D0) + i), inputGetKeyState(K::Enum(K::Key0 + i)));
    auto mods = inputGetModifiersState();
    using M = entry::Modifier;
    actions.set(B::Shift, (mods & (M::LeftShift | M::RightShift)) != 0);
    actions.set(B::Ctrl, (mods & (M::LeftCtrl | M::RightCtrl)) != 0);
    actions.set(B::Alt, (mods & (M::LeftAlt | M::RightAlt)) != 0);
    if (mouse)
        for (auto [button, from] : {std::pair{B::MouseLeft, entry::MouseButton::Left}, {B::MouseRight, entry::MouseButton::Right}, {B::MouseMiddle, entry::MouseButton::Middle}})
            actions.set(button, mouse->m_buttons[from] != 0);
    // The host removes the sticks' dead zones and reports up as negative. All controllers steer the same player.
    auto axis = [&](B button, entry::GamepadAxis::Enum a, float full) {
        int most = 0;
        for (uint16_t i = 0; i < 4; i++) // ENTRY_CONFIG_MAX_GAMEPADS, which the host keeps private.
            if (int v = inputGetGamepadAxis({i}, a); std::abs(v) > std::abs(most))
                most = v;
        actions.set(button, most / full);
    };
    using G = entry::GamepadAxis;
    axis(B::PadLeftX, G::LeftX, 32767), axis(B::PadLeftY, G::LeftY, -32767);
    axis(B::PadRightX, G::RightX, 32767), axis(B::PadRightY, G::RightY, -32767);
    axis(B::PadTriggerL, G::LeftZ, 255), axis(B::PadTriggerR, G::RightZ, 255);
    if (change)
        change();
    actions.update();
}
} // namespace engine
