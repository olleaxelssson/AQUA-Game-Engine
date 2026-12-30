#pragma once
// What a frame costs, over the picture. F8 opens and closes it. It takes no mouse or keys, so the game goes on.
#include "ui.hpp"
#include <algorithm>
#include <array>
#include <bgfx/bgfx.h>
#include <chrono>
#include <engine/log.hpp>
#include <engine/runtime.hpp>
#include <format>
#include <string>
#include <utility>
#include <vector>
#include <windows.h>
#include <psapi.h>
namespace engine {
// Part of a whole in percent, between 0 and 100. 0 when the whole is not known.
inline double percent(double part, double whole) { return whole > 0 ? std::clamp(part * 100 / whole, 0., 100.) : 0; }
class DebugPanel {
    using Clock = std::chrono::steady_clock;
    using Rows = std::vector<std::pair<std::string, double>>;
    static constexpr double every = .5; // Seconds between new numbers: faster cannot be read.
    bool open = false;
    std::array<float, 240> frames{};
    int at = 0, count = 0;
    Clock::time_point last, since;
    double cpuMs = 0, gpuMs = 0, worst = 0; // Sums since `since`, and the longest frame.
    uint64_t ours = 0, all = 0, idle = 0;   // Of the processor, in 100 ns.
    Rows cpu, gpu;                          // Sums since `since`, by name.
    std::vector<std::string> text;
    static uint64_t number(const FILETIME& t) { return uint64_t(t.dwHighDateTime) << 32 | t.dwLowDateTime; }
    static void add(Rows& rows, const std::string& name, double ms) {
        auto it = std::ranges::find(rows, name, &Rows::value_type::first);
        it == rows.end() ? void(rows.emplace_back(name, ms)) : void(it->second += ms);
    }
    void most(const char* title, Rows& rows) {
        std::ranges::sort(rows, std::greater{}, &Rows::value_type::second);
        text.push_back(title);
        for (size_t i = 0; i < std::min<size_t>(rows.size(), 8); i++)
            text.push_back(std::format("  {:6.2f} ms  {}", rows[i].second / count, rows[i].first));
        rows.clear();
    }
    void processor(uint64_t& own, uint64_t& whole, uint64_t& unused) const {
        FILETIME a, b, c, kernel, user;
        own = whole = unused = 0;
        if (GetProcessTimes(GetCurrentProcess(), &a, &b, &kernel, &user))
            own = number(kernel) + number(user);
        if (GetSystemTimes(&c, &kernel, &user)) // The kernel's time includes the idle time.
            whole = number(kernel) + number(user), unused = number(c);
    }
    void write(double seconds, const Stats& drawn, int width, int height, const std::vector<std::string>& game) {
        uint64_t own, whole, unused;
        processor(own, whole, unused);
        const auto* b = bgfx::getStats();
        const double frame = seconds * 1000 / count;
        PROCESS_MEMORY_COUNTERS memory{};
        GetProcessMemoryInfo(GetCurrentProcess(), &memory, sizeof(memory));
        text = {std::format("{:.0f} frames/s   {:.1f} ms   worst {:.1f} ms", count / seconds, frame, worst),
                std::format("CPU  {:.0f} % this game   {:.0f} % all programs   {:.1f} ms game thread", percent(double(own - ours), double(whole - all)),
                            percent(double((whole - all) - (unused - idle)), double(whole - all)), cpuMs / count),
                b->gpuTimerFreq > 0 ? std::format("GPU  {:.0f} % this game   {:.1f} ms", percent(gpuMs / count, frame), gpuMs / count) : "GPU  not measured on this graphics API",
                std::format("Memory  {} MB{}", memory.WorkingSetSize >> 20, b->gpuMemoryUsed > 0 ? std::format("   graphics card {} MB", b->gpuMemoryUsed >> 20) : ""),
                std::format("{} x {}   {}", width, height, bgfx::getRendererName(bgfx::getRendererType())),
                std::format("Draw calls  {}   triangles {:.2f} M", b->numDraw, drawn.triangles / 1e6),
                std::format("Drawn objects  {}   not in view {}   behind others {}   far pictures {}", drawn.objects, drawn.culled - std::min(drawn.culled, drawn.hidden), drawn.hidden, drawn.impostors),
                std::format("Passes  {}   textures {}   loading {}", drawn.passes, b->numTextures, drawn.loading)};
        text.insert(text.end(), game.begin(), game.end());
        most("GPU, longest passes", gpu);
        most("CPU, longest parts (some are inside others)", cpu);
        ours = own, all = whole, idle = unused;
    }

  public:
    bool shown() const { return open; }
    // Between uiBegin and uiEnd. spent: milliseconds of this frame in the game's own thread. game: rows about the game.
    template <class Game> void draw(const Stats& drawn, int width, int height, float size, double spent, Game&& game) {
        if (ImGui::IsKeyPressed(ImGuiKey_F8, false)) {
            open = !open;
            bgfx::setDebug(open ? BGFX_DEBUG_PROFILER : BGFX_DEBUG_NONE); // Times of each pass cost a little.
            profileFrame();                                              // Not what ran before.
            last = since = Clock::now(), count = 0, cpuMs = gpuMs = worst = 0;
            cpu.clear(), gpu.clear(), frames = {}, at = 0, text = {"Measures..."};
            processor(ours, all, idle);
        } else if (open) {
            const auto now = Clock::now();
            const float ms = std::chrono::duration<float, std::milli>(now - std::exchange(last, now)).count();
            frames[size_t(std::exchange(at, (at + 1) % int(frames.size())))] = ms;
            const auto* b = bgfx::getStats();
            const double unit = b->gpuTimerFreq > 0 ? 1000. / double(b->gpuTimerFreq) : 0;
            count++, cpuMs += spent, worst = std::max(worst, double(ms));
            gpuMs += double(std::max<int64_t>(b->gpuTimeEnd - b->gpuTimeBegin, 0)) * unit;
            for (uint16_t i = 0; i < b->numViewStats; i++)
                if (auto& v = b->viewStats[i]; v.gpuTimeEnd > v.gpuTimeBegin)
                    add(gpu, v.name[0] ? v.name : "Unnamed", double(v.gpuTimeEnd - v.gpuTimeBegin) * unit);
            profileFrame();
            for (auto& s : profileResults())
                add(cpu, s.name, s.milliseconds);
            if (const double seconds = std::chrono::duration<double>(now - since).count(); seconds >= every) {
                write(seconds, drawn, width, height, game());
                since = now, count = 0, cpuMs = gpuMs = worst = 0;
            }
        }
        if (!open)
            return;
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * size);
        ImGui::SetNextWindowPos({12, 12});
        ImGui::SetNextWindowBgAlpha(.78f);
        if (ImGui::Begin("Debug", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_AlwaysAutoResize)) {
            for (auto& line : text)
                ImGui::TextUnformatted(line.c_str());
            ImGui::TextUnformatted("The last 240 frames, 0 to 50 ms");
            ImGui::PlotLines("##frames", frames.data(), int(frames.size()), at, nullptr, 0, 50, {ImGui::GetFontSize() * 24, ImGui::GetFontSize() * 3});
        }
        ImGui::End();
        ImGui::PopFont();
    }
};
} // namespace engine
