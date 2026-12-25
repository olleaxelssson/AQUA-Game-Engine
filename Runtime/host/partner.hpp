// The controllers and keys of two players at one computer, and the pictures of a frame. For programs that show a level with a
// SecondPlayer or a Monitor.
#pragma once
#include <engine/component.hpp>
#include <engine/input.hpp>
#include <windows.h>
#include <xinput.h>
#include <algorithm>
#include <cmath>
namespace engine {
class PartnerInput {
    using Read = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
    HMODULE library = LoadLibraryExW(L"xinput1_4.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); // Part of Windows since 8.
    Read read = library ? reinterpret_cast<Read>(GetProcAddress(library, "XInputGetState")) : nullptr;
    ULONGLONG again[XUSER_MAX_COUNT]{}; // Asking for a controller that is not there takes long.
    static float stick(SHORT v) { return std::abs(int(v)) < 8000 ? 0.f : std::clamp(float(v) / 32767, -1.f, 1.f); }

  public:
    PartnerInput() = default;
    PartnerInput(const PartnerInput&) = delete;
    // The last controller is that of the second player. first: gets the keys and the buttons of the first player, without those of the second one.
    Partner poll(Actions* first = nullptr) {
        Partner out;
        XINPUT_STATE pads[2]{}; // Of the first and the second player, when there are two or more.
        int count = 0;
        const auto time = GetTickCount64();
        for (DWORD i = 0; i < XUSER_MAX_COUNT && count < 2; i++)
            if (read && time >= again[i]) {
                if (read(i, &pads[count]) == ERROR_SUCCESS)
                    count++;
                else
                    again[i] = time + 2000;
            }
        auto set = [&](Act act, bool on) { out.acts[size_t(act)] = on; };
        if (count) {
            const auto& p = pads[count - 1].Gamepad;
            out.side = stick(p.sThumbLX), out.ahead = stick(p.sThumbLY), out.turn = stick(p.sThumbRX), out.tilt = stick(p.sThumbRY);
            out.run = p.bLeftTrigger > 100;
            set(Act::Jump, p.wButtons & XINPUT_GAMEPAD_A), set(Act::Use, p.wButtons & XINPUT_GAMEPAD_X), set(Act::Attack, p.bRightTrigger > 100);
        } else {
            auto key = [](int k) { return (GetAsyncKeyState(k) & 0x8000) != 0; };
            out.ahead = float(key(VK_UP)) - float(key(VK_DOWN)), out.turn = float(key(VK_RIGHT)) - float(key(VK_LEFT)), out.run = true;
            set(Act::Jump, key(VK_RSHIFT)), set(Act::Use, key(VK_RETURN)), set(Act::Attack, key(VK_RCONTROL));
        }
        if (first) {
            using B = Button;
            if (!count)
                for (auto b : {B::Up, B::Down, B::Left, B::Right, B::Enter})
                    first->set(b, 0);
            const auto& p = pads[0].Gamepad;
            const auto down = count == 2 ? p.wButtons : WORD(0);
            for (auto [b, bit] : {std::pair{B::PadA, XINPUT_GAMEPAD_A}, {B::PadB, XINPUT_GAMEPAD_B}, {B::PadX, XINPUT_GAMEPAD_X}, {B::PadY, XINPUT_GAMEPAD_Y}, {B::PadThumbL, XINPUT_GAMEPAD_LEFT_THUMB},
                                  {B::PadThumbR, XINPUT_GAMEPAD_RIGHT_THUMB}, {B::PadShoulderL, XINPUT_GAMEPAD_LEFT_SHOULDER}, {B::PadShoulderR, XINPUT_GAMEPAD_RIGHT_SHOULDER}, {B::PadUp, XINPUT_GAMEPAD_DPAD_UP},
                                  {B::PadDown, XINPUT_GAMEPAD_DPAD_DOWN}, {B::PadLeft, XINPUT_GAMEPAD_DPAD_LEFT}, {B::PadRight, XINPUT_GAMEPAD_DPAD_RIGHT}, {B::PadBack, XINPUT_GAMEPAD_BACK}, {B::PadStart, XINPUT_GAMEPAD_START}})
                first->set(b, (down & bit) != 0);
            const bool two = count == 2;
            first->set(B::PadLeftX, two ? stick(p.sThumbLX) : 0), first->set(B::PadLeftY, two ? stick(p.sThumbLY) : 0);
            first->set(B::PadRightX, two ? stick(p.sThumbRX) : 0), first->set(B::PadRightY, two ? stick(p.sThumbRY) : 0);
            first->set(B::PadTriggerL, two ? p.bLeftTrigger / 255.f : 0), first->set(B::PadTriggerR, two ? p.bRightTrigger / 255.f : 0);
        }
        return out;
    }
};
inline bool hasPartner(const Level& level) {
    return std::ranges::any_of(level.objects, [](auto& o) { return !o.components.empty() && findComponent(o, "SecondPlayer"); });
}
// Draws the pictures of the monitors, that of the player, and that of the second one when the picture is divided. The place and
// the size are those of the whole. level: with what shows, see Animations::shown. aspect of `camera`: that of its part.
inline Stats renderAll(Lighting& gpu, const Components* parts, const Level& level, std::span<const Matrix> poses, const Camera& camera, uint16_t width, uint16_t height,
                       const PostSettings& look, uint16_t first = 0, uint16_t x = 0, uint16_t y = 0) {
    const bool split = parts && parts->splits();
    const bool down = split && parts->second()->split == 1;
    const uint16_t w = split && !down ? width / 2 : width, h = down ? height / 2 : height;
    const auto from = first;
    if (parts && w && h)
        for (auto& s : parts->screens(camera, float(w) / h))
            if (first < from + 80) // The other pictures need views too.
                first = gpu.monitor(s.image, level, poses, s.camera, s.width, s.height, look, first);
    auto stats = gpu.render(level, poses, camera, w, h, look, first, UINT16_MAX, x, y);
    if (split) {
        auto other = parts->second()->eye;
        other.clear = camera.clear, other.farPlane = camera.farPlane;
        gpu.choose(1);
        const auto more = gpu.render(level, poses, other, w, h, look, uint16_t(first + stats.views), UINT16_MAX, uint16_t(x + (down ? 0 : width - w)), uint16_t(y + (down ? height - h : 0)));
        gpu.choose(0);
        stats.draws += more.draws, stats.triangles += more.triangles, stats.views = uint16_t(stats.views + more.views);
    }
    return stats;
}
// Of the picture of the first player, for Components::view.
inline float partAspect(const Components* parts, float aspect) {
    return !parts || !parts->splits() ? aspect : parts->second()->split == 1 ? aspect * 2 : aspect / 2;
}
} // namespace engine
