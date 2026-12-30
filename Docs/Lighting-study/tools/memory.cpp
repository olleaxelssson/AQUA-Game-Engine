#include "check.hpp"
#include <engine/bounce.hpp>
#include <windows.h>
#include <psapi.h>
#include <atomic>
#include <thread>
static double used() { PROCESS_MEMORY_COUNTERS_EX m{}; GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&m, sizeof(m)); return double(m.PrivateUsage) / 1048576; }
int main() {
    for (float meters : {32.f, 48.f, 200.f}) {
        auto level = Level::load("D:/Github/Engine/build/lighting/work/Runtime/assets/Forest.level");
        level.look.natural = meters;
        const auto env = buildEnvironment("", level.zenith, level.horizon, level.ground);
        const auto poses = level.matrices();
        RoomFiles files;
        const auto room = roomsOf(level, poses, {0, 2, 0}).at(0);
        const double before = used();
        std::atomic<bool> done{};
        double most = before;
        std::thread watch([&] { while (!done) most = std::max(most, used()), Sleep(1); });
        const auto light = lightRoom(room, level, poses, level.lights, env, files, 10000);
        done = true, watch.join();
        const double after = used();
        for (int i = 0; i < 6; i++) lightRoom(room, level, poses, level.lights, env, files, 10000);
        const int w = light.size[0] * 5, h = light.size[1], d = light.size[2];
        std::cout << meters << " m: grid " << light.size[0] << " x " << h << " x " << d << ", mirror " << light.mirror.size() << " floats, texture " << w * h * d * 8 / 1024 << " KB without a mirror, peak of the job +" << most - before << " MB, kept after one +" << after - before << " MB, after seven +" << used() - before << " MB\n";
    }
}
