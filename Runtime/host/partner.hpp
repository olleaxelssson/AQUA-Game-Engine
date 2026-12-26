// The controllers and keys of the players at one computer, and the pictures of a frame. For programs that show a level with a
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
    // others: how many players besides the first. The first player has a controller only when there is one for each. Who has none after
    // that gets the arrow keys. flat: a 2D level. first: gets the keys and the buttons of the first player, without those of the others.
    Partners poll(size_t others, bool flat, Actions* first = nullptr) {
        Partners out;
        others = std::clamp<size_t>(others, 1, out.size());
        XINPUT_STATE pads[XUSER_MAX_COUNT]{};
        size_t count = 0;
        const auto time = GetTickCount64();
        for (DWORD i = 0; i < XUSER_MAX_COUNT && count <= others; i++)
            if (read && time >= again[i]) {
                if (read(i, &pads[count]) == ERROR_SUCCESS)
                    count++;
                else
                    again[i] = time + 2000;
            }
        const bool all = count > others;
        for (size_t i = 0; i < std::min(others, count); i++) {
            const auto& p = pads[i + all].Gamepad;
            out[i] = {stick(p.sThumbLX), stick(p.sThumbLY), stick(p.sThumbRX), stick(p.sThumbRY), p.bLeftTrigger > 100};
            out[i].acts[size_t(Act::Jump)] = p.wButtons & XINPUT_GAMEPAD_A, out[i].acts[size_t(Act::Use)] = p.wButtons & XINPUT_GAMEPAD_X, out[i].acts[size_t(Act::Attack)] = p.bRightTrigger > 100;
        }
        if (count < others) {
            auto key = [](int k) { return (GetAsyncKeyState(k) & 0x8000) != 0; };
            auto& o = out[count];
            const float across = float(key(VK_RIGHT)) - float(key(VK_LEFT));
            o.ahead = float(key(VK_UP)) - float(key(VK_DOWN)), (flat ? o.side : o.turn) = across, o.run = true;
            o.acts[size_t(Act::Jump)] = key(VK_RSHIFT), o.acts[size_t(Act::Use)] = key(VK_RETURN), o.acts[size_t(Act::Attack)] = key(VK_RCONTROL);
        }
        if (first) {
            using B = Button;
            if (count < others)
                for (auto b : {B::Up, B::Down, B::Left, B::Right, B::Enter})
                    first->set(b, 0);
            const auto& p = pads[0].Gamepad;
            const auto down = all ? p.wButtons : WORD(0);
            for (auto [b, bit] : {std::pair{B::PadA, XINPUT_GAMEPAD_A}, {B::PadB, XINPUT_GAMEPAD_B}, {B::PadX, XINPUT_GAMEPAD_X}, {B::PadY, XINPUT_GAMEPAD_Y}, {B::PadThumbL, XINPUT_GAMEPAD_LEFT_THUMB},
                                  {B::PadThumbR, XINPUT_GAMEPAD_RIGHT_THUMB}, {B::PadShoulderL, XINPUT_GAMEPAD_LEFT_SHOULDER}, {B::PadShoulderR, XINPUT_GAMEPAD_RIGHT_SHOULDER}, {B::PadUp, XINPUT_GAMEPAD_DPAD_UP},
                                  {B::PadDown, XINPUT_GAMEPAD_DPAD_DOWN}, {B::PadLeft, XINPUT_GAMEPAD_DPAD_LEFT}, {B::PadRight, XINPUT_GAMEPAD_DPAD_RIGHT}, {B::PadBack, XINPUT_GAMEPAD_BACK}, {B::PadStart, XINPUT_GAMEPAD_START}})
                first->set(b, (down & bit) != 0);
            first->set(B::PadLeftX, all ? stick(p.sThumbLX) : 0), first->set(B::PadLeftY, all ? stick(p.sThumbLY) : 0);
            first->set(B::PadRightX, all ? stick(p.sThumbRX) : 0), first->set(B::PadRightY, all ? stick(p.sThumbRY) : 0);
            first->set(B::PadTriggerL, all ? p.bLeftTrigger / 255.f : 0), first->set(B::PadTriggerR, all ? p.bRightTrigger / 255.f : 0);
        }
        return out;
    }
};
// How many players there are besides the first.
inline size_t partnersOf(const Level& level) {
    return size_t(std::ranges::count_if(level.objects, [](auto& o) { return !o.components.empty() && findComponent(o, "SecondPlayer"); }));
}
inline std::vector<Pane> picturesOf(const Components* parts, uint16_t w, uint16_t h) {
    return parts && parts->splits() ? divide(parts->others().size() + 1, parts->others()[0].split == 1, w, h) : divide(1, false, w, h);
}
// Draws the pictures of the monitors, and those of all players when the picture is divided. The place and the size are those of
// the whole. level: with what shows, see Animations::shown. aspect of `camera`: that of its part.
inline Stats renderAll(Lighting& gpu, const Components* parts, const Level& level, std::span<const Matrix> poses, const Camera& camera, uint16_t width, uint16_t height,
                       const PostSettings& look, uint16_t first = 0, uint16_t x = 0, uint16_t y = 0) {
    const auto places = picturesOf(parts, width, height);
    const auto [px, py, w, h] = places[0];
    const auto from = first;
    if (parts && w && h)
        for (auto& s : parts->screens(camera, float(w) / h))
            if (first < from + 80) // The other pictures need views too.
                first = gpu.monitor(s.image, level, poses, s.camera, s.width, s.height, look, first);
    auto stats = gpu.render(level, poses, camera, w, h, look, first, UINT16_MAX, x, y);
    for (size_t i = 1; i < places.size(); i++) {
        auto other = parts->others()[i - 1].eye;
        other.clear = camera.clear, other.farPlane = camera.farPlane;
        gpu.choose(i);
        const auto more = gpu.render(level, poses, other, places[i].w, places[i].h, look, uint16_t(first + stats.views), UINT16_MAX, uint16_t(x + places[i].x), uint16_t(y + places[i].y));
        gpu.choose(0);
        stats.draws += more.draws, stats.triangles += more.triangles, stats.views = uint16_t(stats.views + more.views);
    }
    return stats;
}
// Of the picture of the first player, for Components::view.
inline float partAspect(const Components* parts, float aspect) {
    const auto first = picturesOf(parts, 1000, 1000)[0];
    return aspect * first.w / first.h;
}
} // namespace engine
