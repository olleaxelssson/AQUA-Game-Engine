// What an update of the natural light takes, and if the light at a place stays when the box moves on.
#include "check.hpp"
#include <engine/bounce.hpp>
#include <engine/math.hpp>
#include <engine/terrain.hpp>
#include <chrono>
using Clock = std::chrono::steady_clock;
static double ms(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }
int main() {
    auto level = Level::load("D:/Github/Engine/build/lighting/work/Runtime/assets/Forest.level");
    level.look.natural = 32;
    auto t = Clock::now();
    const auto even = buildEnvironment("", level.zenith, level.horizon, level.ground);
    std::cout << "sky, all sides the same " << ms(t) << " ms\n", t = Clock::now();
    const auto env = buildEnvironment("", level.zenith, level.horizon, level.ground, 0, {.sun = unit(level.sun), .shines = 1});
    std::cout << "sky with sides " << ms(t) << " ms; light on flat ground (green) " << even.sh[0][1] + even.sh[1][1] - even.sh[8][1] << " -> " << env.sh[0][1] + env.sh[1][1] - env.sh[8][1] << "\n";
    const auto poses = level.matrices();
    RoomFiles files;
    for (size_t plants : {size_t(390), size_t(10000)}) {
        const auto a = roomsOf(level, poses, {0, 2, 0}).at(0), b = roomsOf(level, poses, {9, 2, 0}).at(0);
        t = Clock::now();
        const auto x = lightRoom(a, level, poses, level.lights, env, files, plants);
        const double first = ms(t);
        t = Clock::now();
        const auto y = lightRoom(b, level, poses, level.lights, env, files, plants);
        const double again = ms(t);
        const auto same = lightRoom(a, level, poses, level.lights, env, files, plants);
        const float cell = (a.high.x - a.low.x) / float(x.size[0]);
        const int by = int(std::lround((b.low.x - a.low.x) / cell));
        double off = 0, sum = 0, worst = 0;
        for (int i = 0; i < int(x.points.size() / 12); i++) { // Outside of the soft edge.
            const int at = i % x.size[0];
            if (at < by + 3 || at >= x.size[0] - 3 || i / x.size[0] / x.size[1] < 3 || i / x.size[0] / x.size[1] >= x.size[2] - 3)
                continue;
            const float p = x.points[size_t(i) * 12 + 4], q = y.points[size_t(i - by) * 12 + 4];
            off += std::abs(p - q), sum += p, worst = std::max(worst, double(std::abs(p - q) / std::max(p, .05f)));
        }
        std::cout << plants << " plants: first " << first << " ms, again " << again << " ms, moved " << by << " points: mean change " << 100 * off / sum << " %, worst " << 100 * worst << " %, same twice " << (same.points == x.points) << ", floats kept " << x.points.size() + x.walls.size() + x.sees.size() << "\n";
    }
}
