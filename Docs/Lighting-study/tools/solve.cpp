// The light in the open air on the CPU: how good the leaves are beside real triangles, and what a solve takes.
#include "check.hpp"
#include <engine/bounce.hpp>
#include <engine/terrain.hpp>
#ifdef AFTER
#include "../src/leaves.hpp"
#endif
#include <chrono>
using Clock = std::chrono::steady_clock;
static double ms(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }
int main() {
    const std::string root = "D:/Github/Engine/build/lighting/work/Runtime/assets/";
#ifdef AFTER
    for (std::string name : {"tree.glb#mesh0.0", "branch.glb#mesh0.0", "grass.glb#mesh0.0", "stone.glb#mesh0.0"}) {
        const auto mesh = readModel(root + name);
        const auto shape = plantShape(mesh, "", 0);
        float area = 0;
        for (auto& c : shape.clumps) area += c.area;
        for (float cell : {.5f, 1.f, 2.f}) {
            Leaves l;
            l.cell = cell;
            for (int k = 0; k < 3; k++) l.low[k] = -8, l.size[k] = 16;
            l.dense.assign(4096, 0), l.glow.assign(4096, Color{0, 0, 0});
            for (auto& c : shape.clumps) {
                const int x = int(std::floor(c.at.x / cell)) + 8, y = int(std::floor(c.at.y / cell)) + 8, z = int(std::floor(c.at.z / cell)) + 8;
                l.dense[l.index(x, y, z)] += c.area * .5f / (cell * cell * cell);
            }
            double truth = 0, mine = 0, n = 0;
            for (int i = 0; i < 700; i++) { // From places under and beside it, to all sides above.
                auto part = [&](float k) { return float(i) * k - std::floor(float(i) * k); };
                const Vec3 from{part(.7548f) * 5 - 2.5f, .3f, part(.5698f) * 5 - 2.5f};
                const float y = part(.6180f) * .95f + .05f, r = std::sqrt(1 - y * y), a = part(.3247f) * 2 * pi;
                const Vec3 way{r * std::cos(a), y, r * std::sin(a)};
                bool hit = false;
                for (size_t k = 0; k + 2 < mesh.size() && !hit; k += 3) {
                    const Vec3 ab = mesh[k + 1].pos - mesh[k].pos, ac = mesh[k + 2].pos - mesh[k].pos, p = cross(way, ac), s = from - mesh[k].pos, q = cross(s, ab);
                    const float det = dot(ab, p);
                    if (std::abs(det) < 1e-12f) continue;
                    const float u = dot(s, p) / det, v = dot(way, q) / det;
                    hit = u >= 0 && v >= 0 && u + v <= 1 && dot(ac, q) / det > 0;
                }
                truth += (hit ? 0 : 1) * y, mine += l.through(from, way, INFINITY) * y, n += y;
            }
            std::cout << name << " clumps " << shape.clumps.size() << " area " << area << " cell " << cell << ": sky through triangles " << truth / n << ", leaves " << mine / n << "\n";
        }
    }
#endif
    const auto level = Level::load(root + "Forest.level");
    const auto env = buildEnvironment(level.environment, level.zenith, level.horizon, level.ground, level.turn);
    struct Case { const char* name; Room room; };
    for (auto& [name, room] : {Case{"study 24x8x24 at 2", {0, {-12, 0, -12}, {12, 8, 12}, 2, false, 1, true}}, Case{"natural 48", {0, {-48, -12, -48}, {48, 12, 48}, 2, false, 1, true}}, Case{"natural 24", {0, {-24, -12, -24}, {24, 12, 24}, 2, false, 1, true}}}) {
        RoomFiles files;
#ifdef AFTER
        for (size_t limit : {size_t(0), size_t(390), size_t(10000)})
#else
        for (int limit = 0; limit < 1; limit++)
#endif
        {
            double best = 1e9, first = 0;
            RoomLight r;
            for (int i = 0; i < 2; i++) {
                const auto t = Clock::now();
#ifdef AFTER
                r = lightRoom(room, level, level.matrices(), level.lights, env, files, limit);
#else
                r = lightRoom(room, level, level.matrices(), level.lights, env, files);
#endif
                (i ? best : first) = ms(t);
            }
            double up = 0, down = 0, n = 0;
            for (int i = 0; i < int(r.points.size() / 12); i++) {
                const float y = room.low.y + (float(i / r.size[0] % r.size[1]) + .5f) * (room.high.y - room.low.y) / float(r.size[1]);
                if (y < .5f || y > 2.5f) continue;
                up += r.points[size_t(i) * 12 + 4] + r.points[size_t(i) * 12 + 6], down += r.points[size_t(i) * 12 + 4] - r.points[size_t(i) * 12 + 6], n++;
            }
            std::cout << name << " plants " << limit << ": first/again " << first << " / " << best << " ms, green up " << up / n << " down " << down / n << "\n";
        }
        auto t = Clock::now();
#ifdef AFTER
        std::map<size_t, GroundState> known;
        roomState(room, level, level.matrices(), level.lights, 10000, &known);
        const double cold = ms(t);
        const auto poses = level.matrices();
        t = Clock::now();
        for (int i = 0; i < 100; i++) roomState(room, level, poses, level.lights, 10000, &known);
        std::cout << "state cold " << cold << " ms, known " << ms(t) / 100 << " ms";
        t = Clock::now();
#endif
        auto copy = level;
        std::cout << " copy of the level " << ms(t) << " ms\n";
    }
}
