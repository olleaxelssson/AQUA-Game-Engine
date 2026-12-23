#pragma once
// Turns the motors of the controllers, with XInput. Give it Components::rumble() in each frame, and {} while the game is paused.
#include <engine/component.hpp>
#include <windows.h>
#include <xinput.h>
#include <algorithm>
namespace engine {
class PadRumble {
    using Send = DWORD(WINAPI*)(DWORD, XINPUT_VIBRATION*);
    HMODULE library = LoadLibraryExW(L"xinput1_4.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); // Part of Windows since 8.
    Send send = library ? reinterpret_cast<Send>(GetProcAddress(library, "XInputSetState")) : nullptr;
    XINPUT_VIBRATION now{};
    ULONGLONG again[XUSER_MAX_COUNT]{}; // Asking for a controller that is not there takes long.

  public:
    PadRumble() = default;
    PadRumble(const PadRumble&) = delete;
    ~PadRumble() { set({}); }
    void set(Rumble r) {
        auto speed = [](float v) { return WORD(std::clamp(v, 0.f, 1.f) * 255 + .5f) * 257; };
        XINPUT_VIBRATION wanted{WORD(speed(r.strong)), WORD(speed(r.weak))};
        if (!send || (wanted.wLeftMotorSpeed == now.wLeftMotorSpeed && wanted.wRightMotorSpeed == now.wRightMotorSpeed))
            return;
        now = wanted;
        const auto time = GetTickCount64();
        for (DWORD i = 0; i < XUSER_MAX_COUNT; i++)
            if (time >= again[i] && send(i, &wanted) == ERROR_DEVICE_NOT_CONNECTED)
                again[i] = time + 2000;
    }
};
} // namespace engine
