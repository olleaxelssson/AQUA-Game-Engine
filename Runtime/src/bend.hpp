#pragma once
// Where somebody walked, plants lie for a while. A picture of 16 meters around the camera that repeats, so that nothing moves in it when the
// camera does. See trodden in push.sh.
#include <algorithm>
#include <array>
#include <cmath>
#include <engine/math.hpp>
#include <vector>
namespace engine {
class BendField {
  public:
    static constexpr int cells = 128;
    static constexpr float width = 16, cell = width / cells;
    struct Cell {
        float x = 0, z = 0, much = 0, high = 0; // The way that it lies, how much, and the height of the ground there.
    };
    std::vector<Cell> all = std::vector<Cell>(size_t(cells) * cells);
    int middleX = 0, middleZ = 0; // In cells.
    bool any = false;
    // feet: xyz and a radius, as for Lighting::push. dt: seconds since the last call.
    void step(const std::vector<std::array<float, 4>>& feet, Vec3 eye, float dt) {
        const int x = int(std::floor(eye.x / cell)), z = int(std::floor(eye.z / cell));
        if (any) // What comes in at the other side is new land.
            for (int j = 0; j < cells && (x != middleX || z != middleZ); j++)
                for (int i = 0; i < cells; i++) {
                    const int wx = worldOf(i, middleX), wz = worldOf(j, middleZ);
                    if (wx != worldOf(i, x) || wz != worldOf(j, z))
                        all[size_t(j) * cells + size_t(i)] = {};
                }
        middleX = x, middleZ = z;
        const float keep = std::exp(-std::max(dt, 0.f) * .3f);
        bool left = false;
        for (auto& c : all)
            if (c.much > 0)
                c.much = c.much * keep - .02f * dt, left |= c.much > .01f, c.much = c.much > .01f ? c.much : 0;
        for (auto& f : feet) {
            if (!(f[3] > 0) || !std::isfinite(f[0] + f[1] + f[2] + f[3]))
                continue;
            const Vec3 to{f[0], f[1], f[2]};
            Vec3 from = to; // Those who were near walked here. A farther one jumped, and leaves nothing between.
            float best = 1.2f;
            for (auto& w : were)
                if (const float away = length(to - w); away < best)
                    best = away, from = w;
            press(from, to, std::min(f[3] * 1.5f, 1.5f)), left = true;
        }
        were.clear();
        for (auto& f : feet)
            were.push_back({f[0], f[1], f[2]});
        any = left;
    }
    std::vector<uint8_t> bytes() const {
        std::vector<uint8_t> out(all.size() * 4);
        for (size_t i = 0; i < all.size(); i++) {
            auto& c = all[i];
            auto byte = [](float v) { return uint8_t(std::clamp(v, 0.f, 1.f) * 255 + .5f); };
            out[4 * i] = byte(c.x * .5f + .5f), out[4 * i + 1] = byte(c.z * .5f + .5f), out[4 * i + 2] = byte(c.much), out[4 * i + 3] = byte(c.high / 32 - std::floor(c.high / 32));
        }
        return out;
    }
    const Cell& at(float x, float z) const { return all[size_t(wrap(int(std::floor(z / cell)))) * cells + size_t(wrap(int(std::floor(x / cell))))]; }

  private:
    std::vector<Vec3> were; // The feet of the step before.
    static int wrap(int v) { return (v % cells + cells) % cells; }
    static int worldOf(int i, int middle) { return middle - cells / 2 + wrap(i - (middle - cells / 2)); }
    void press(Vec3 from, Vec3 to, float radius) {
        const float half = width / 2 - cell;
        const Vec3 way{to.x - from.x, 0, to.z - from.z};
        const float long_ = way.x * way.x + way.z * way.z;
        auto range = [&](float a, float b, int middle) {
            return std::pair{std::max(int(std::floor((std::min(a, b) - radius) / cell)), middle - int(half / cell)), std::min(int(std::floor((std::max(a, b) + radius) / cell)), middle + int(half / cell))};
        };
        const auto [x0, x1] = range(from.x, to.x, middleX);
        const auto [z0, z1] = range(from.z, to.z, middleZ);
        for (int z = z0; z <= z1; z++)
            for (int x = x0; x <= x1; x++) {
                const float px = (float(x) + .5f) * cell, pz = (float(z) + .5f) * cell;
                const float t = long_ > 1e-8f ? std::clamp(((px - from.x) * way.x + (pz - from.z) * way.z) / long_, 0.f, 1.f) : 1;
                const float dx = px - from.x - way.x * t, dz = pz - from.z - way.z * t, away = std::hypot(dx, dz), much = 1 - away / radius;
                auto& c = all[size_t(wrap(z)) * cells + size_t(wrap(x))];
                if (much <= 0 || much < c.much)
                    continue;
                // Along with the feet, and a little away from them.
                const float one = long_ > 1e-8f ? 1.f / std::sqrt(long_) : 0;
                const float out_ = (one > 0 ? .7f : 1) * std::min(away / (radius * .3f), 1.f) / std::max(away, .02f);
                float wx = dx * out_ + way.x * one, wz = dz * out_ + way.z * one;
                const float size = std::max(std::hypot(wx, wz), 1e-3f);
                c = {wx / size, wz / size, std::min(much * 2.2f, 1.f), to.y};
            }
    }
};
} // namespace engine
