#include <algorithm>
#include <cmath>
#include <engine/cover.hpp>
#include <engine/math.hpp>
namespace engine {
namespace {
uint32_t mixed(uint32_t h) { // The end of MurmurHash3, public domain.
    h ^= h >> 16, h *= 0x85ebca6bu, h ^= h >> 13, h *= 0xc2b2ae35u;
    return h ^ h >> 16;
}
float chance(uint32_t seed, int x, int z, uint32_t n) { // 0 to 1, always the same for the same numbers.
    return float(mixed(mixed(mixed(seed * 0x9e3779b9u + n) ^ uint32_t(x) * 0x27d4eb2du) ^ uint32_t(z) * 0x165667b1u) >> 8) / float(1 << 24);
}
float smooth(float low, float high, float v) {
    const float t = std::clamp((v - low) / (high - low), 0.f, 1.f);
    return t * t * (3 - 2 * t);
}
float patches(uint32_t seed, float x, float z) {
    const int cx = int(std::floor(x)), cz = int(std::floor(z));
    const float u = smooth(0, 1, x - float(cx)), v = smooth(0, 1, z - float(cz));
    return std::lerp(std::lerp(chance(seed, cx, cz, 9), chance(seed, cx + 1, cz, 9), u), std::lerp(chance(seed, cx, cz + 1, 9), chance(seed, cx + 1, cz + 1, 9), u), v);
}
} // namespace
Cover::Cover(std::shared_ptr<const Terrain> of) : land(std::move(of)) {
    auto& t = *land;
    if (std::ranges::none_of(t.kinds, [](auto& k) { return k.canopy > 0; }) || t.plants.empty())
        return;
    step = std::max(.5f, t.size / 1024), side = int(std::ceil(t.size / step)) + 1;
    trees.resize(size_t(side) * size_t(side));
    for (auto& p : t.plants) {
        auto& k = t.kinds[size_t(p.kind)];
        const float wide = k.canopy * p.size, trunk = k.canopy > 0 ? std::max(k.trunk * p.size * 1.25f, step * .75f) : 0;
        auto point = [&](float v) { return std::clamp(int(std::round((v + t.size / 2) / step)), 0, side - 1); };
        for (int z = point(p.z - wide); wide > 0 && z <= point(p.z + wide); z++)
            for (int x = point(p.x - wide); x <= point(p.x + wide); x++) {
                const float away = std::hypot(float(x) * step - t.size / 2 - p.x, float(z) * step - t.size / 2 - p.z);
                auto& q = trees[size_t(z) * size_t(side) + size_t(x)];
                const float open = (1 - q[0] / 255.f) * (1 - .85f * (1 - smooth(.55f, 1, away / wide))); // Two crowns let less through than one.
                q[0] = uint8_t(255 * (1 - open) + .5f);
                if (away < trunk)
                    q[1] = 255;
            }
    }
}
float Cover::shade(float x, float z) const {
    if (!side)
        return 0;
    const float u = std::clamp((x + land->size / 2) / step, 0.f, float(side) - 1.001f), v = std::clamp((z + land->size / 2) / step, 0.f, float(side) - 1.001f);
    const size_t i = size_t(v) * size_t(side) + size_t(u);
    const float fu = u - std::floor(u), fv = v - std::floor(v);
    return std::lerp(std::lerp(float(trees[i][0]), float(trees[i + 1][0]), fu), std::lerp(float(trees[i + size_t(side)][0]), float(trees[i + size_t(side) + 1][0]), fu), fv) / 255;
}
bool Cover::shadesChanged(const Cover& o, float x0, float z0, float x1, float z1) const {
    if (side != o.side || step != o.step)
        return true;
    auto point = [&](float v, int more) { return std::clamp(int(std::floor((v + land->size / 2) / step)) + more, 0, side - 1); };
    for (int z = point(z0, 0); side && z <= point(z1, 1); z++) {
        const auto from = trees.begin() + ptrdiff_t(z) * side;
        if (!std::equal(from + point(x0, 0), from + point(x1, 1) + 1, o.trees.begin() + ptrdiff_t(z) * side + point(x0, 0)))
            return true;
    }
    return false;
}
std::pair<float, CoverSays> Cover::at(int kind, float x, float z) const {
    auto& t = *land;
    auto& k = t.kinds.at(size_t(kind));
    const float half = t.size / 2, cell = t.size / float(t.cells);
    if (!(std::abs(x) < half && std::abs(z) < half))
        return {0.f, CoverSays::Outside};
    const float u = (x + half) / cell, v = (z + half) / cell, fu = u - std::floor(u), fv = v - std::floor(v);
    const int cx = std::min(int(u), t.cells - 1), cz = std::min(int(v), t.cells - 1);
    if (t.hole(cx, cz))
        return {0.f, CoverSays::Hole};
    auto mean = [&](auto value) { // Between the four points around the place.
        const size_t row = size_t(t.cells + 1), i = size_t(cz) * row + size_t(cx);
        return std::lerp(std::lerp(value(i), value(i + 1), fu), std::lerp(value(i + row), value(i + row + 1), fu), fv);
    };
    float all = 1, least = 1;
    auto why = CoverSays::Grows;
    auto hold = [&](float part, CoverSays says) {
        all *= part;
        if (part < least)
            least = part, why = says;
    };
    const float y = t.height(x, z), d = std::min(cell, .5f) / 2;
    if (y < k.lowest)
        return {0.f, CoverSays::Low};
    if (y > k.highest)
        return {0.f, CoverSays::High};
    hold(1 - smooth(k.steep * .7f, k.steep + 1e-4f, std::hypot(t.height(x + d, z) - t.height(x - d, z), t.height(x, z + d) - t.height(x, z - d)) / (2 * d)), CoverSays::Steep);
    hold(smooth(.05f, .75f, mean([&](size_t i) {
        float sum = 0;
        for (size_t l = 0; l < 4; l++)
            sum += t.weights[i][l] / 255.f * k.layers[l];
        return sum;
    })), CoverSays::Layer);
    if (!t.cover.empty())
        hold(std::min(mean([&](size_t i) { return t.cover[i] / 128.f; }), 2.f), CoverSays::Erased);
    if (side) {
        const auto i = size_t(std::clamp(int(std::round((z + half) / step)), 0, side - 1)) * size_t(side) + size_t(std::clamp(int(std::round((x + half) / step)), 0, side - 1));
        if (trees[i][1])
            return {0.f, CoverSays::Trunk};
    }
    const float dark = shade(x, z);
    hold(k.shade < 0 ? 1 + k.shade * dark : 1 - k.shade * (1 - dark), CoverSays::Shade);
    if (k.gather > 0) {
        const uint32_t seed = k.seed * 31 + 7;
        const float n = .75f * patches(seed, x / k.clump, z / k.clump) + .25f * patches(seed + 1, x / k.clump * 2.7f, z / k.clump * 2.7f);
        hold(std::lerp(1.f, smooth(.4f, .62f, n), k.gather), CoverSays::Clump);
    }
    return {all, all > .02f ? CoverSays::Grows : why};
}
void Cover::grow(int kind, float x0, float z0, float x1, float z1, std::span<const CoverBlock> blocks, std::vector<CoverPlant>& out) const {
    auto& k = land->kinds.at(size_t(kind));
    if (!(k.density > 0))
        return;
    // One place in each cell, so that two plants are never closer than a third of a cell, also at the seam of two parts. Cells below 0 are as good.
    const float cell = 1 / std::sqrt(k.density);
    auto first = [&](float v) { return int(std::ceil(v / cell - 1e-4f)); };
    for (int cz = first(z0); cz < first(z1); cz++)
        for (int cx = first(x0); cx < first(x1); cx++) {
            auto roll = [&](uint32_t n) { return chance(k.seed, cx, cz, n); };
            const float x = (float(cx) + .5f + .67f * (roll(0) - .5f)) * cell, z = (float(cz) + .5f + .67f * (roll(1) - .5f)) * cell;
            const float pass = roll(2);
            if (const auto [part, says] = at(kind, x, z); pass >= part)
                continue;
            if (std::ranges::any_of(blocks, [&](auto& b) {
                    const float c = std::cos(b.turn), s = std::sin(b.turn), u = ((x - b.x) * c - (z - b.z) * s) / b.wide, v = ((x - b.x) * s + (z - b.z) * c) / b.deep;
                    return u * u + v * v < 1;
                }))
                continue;
            const float tall = std::clamp(.65f * roll(3) + .5f * patches(k.seed * 31 + 9, x / k.clump, z / k.clump) - .08f, 0.f, 1.f); // Neighbors are about as tall.
            out.push_back({x, z, roll(4) * 2 * pi, std::lerp(k.smallest, k.largest, tall), kind, roll(5)});
        }
}
} // namespace engine
