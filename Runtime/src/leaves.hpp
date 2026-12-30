#pragma once
// What the plants of terrains hold back of the light on its way through them, for the light that bounces (bounce.cpp). A plant is too
// fine for that light, so each one gives the area of its leaves and its trunk to the cubes of the world that it stands in. A ray then
// loses light in each cube (Beer and Lambert), and gets what the leaves there throw on.
#include "internal.hpp"
#include <engine/bounce.hpp>
#include <engine/math.hpp>
#include <map>
namespace engine {
// texture and cutout: of the material. Where its picture is more see-through than cutout, there is nothing.
inline PlantShape plantShape(std::span<const LitVertex> mesh, const std::string& texture, float cutout) {
    PlantShape out;
    if (mesh.size() < 3)
        return out;
    const auto box = boundsOf(mesh);
    const float cell = std::max({box.extent[0], box.extent[1], box.extent[2], 1e-4f}) * 2 / 10;
    Image picture{};
    if (cutout > 0 && !texture.empty())
        picture = readImage(texture);
    auto there = [&](float u, float v) {
        if (picture.pixels.empty())
            return true;
        const int x = std::min(int((u - std::floor(u)) * float(picture.width)), picture.width - 1), y = std::min(int((v - std::floor(v)) * float(picture.height)), picture.height - 1);
        return float(picture.pixels[(size_t(y) * size_t(picture.width) + size_t(x)) * 4 + 3]) >= cutout * 255;
    };
    std::map<std::array<int, 3>, PlantShape::Clump> cells;
    for (size_t i = 0; i + 2 < mesh.size(); i += 3) {
        auto &a = mesh[i], &b = mesh[i + 1], &c = mesh[i + 2];
        const Vec3 ab = b.pos - a.pos, ac = c.pos - a.pos;
        const float area = length(cross(ab, ac)) / 2;
        if (!(area > 0) || !std::isfinite(area))
            continue;
        const int least = picture.pixels.empty() ? 1 : 8, cuts = std::clamp(int(std::ceil(std::max({length(ab), length(ac), length(ac - ab)}) / cell)), least, 32);
        for (int y = 0; y < cuts; y++)
            for (int x = 0; x < 2 * (cuts - y) - 1; x++) { // The middles of cuts * cuts equal triangles.
                const float s = (float(x / 2) + (x % 2 ? 2 : 1) / 3.f) / float(cuts), t = (float(y) + (x % 2 ? 2 : 1) / 3.f) / float(cuts), part = area / float(cuts * cuts);
                if (!there(a.u + (b.u - a.u) * s + (c.u - a.u) * t, a.v + (b.v - a.v) * s + (c.v - a.v) * t))
                    continue;
                const Vec3 p = a.pos + ab * s + ac * t;
                auto& clump = cells[{int(std::floor(p.x / cell)), int(std::floor(p.y / cell)), int(std::floor(p.z / cell))}];
                clump.at += p * part, clump.area += part;
            }
    }
    // Leaves that lie close to each other hide each other, so a clump never holds back more than its own size does.
    const float face = 2 * cell * cell;
    for (auto& [_, clump] : cells)
        out.clumps.push_back({clump.at * (1 / clump.area), face * (1 - std::exp(-clump.area / face))});
    return out;
}
struct Leaves {
    float cell = 1;                    // Meters. The cubes keep their places in the world, so the light does not change when the region moves.
    int low[3]{}, size[3]{};           // In cubes.
    std::vector<float> dense;          // For each cube: the part of the light that a meter takes, as in exp(-dense * meters).
    std::vector<Color> glow;           // What it sends to all sides. Until light() the color of the leaves.
    bool empty() const { return dense.empty(); }
    size_t index(int x, int y, int z) const { return (size_t(z) * size_t(size[1]) + size_t(y)) * size_t(size[0]) + size_t(x); }
    Vec3 middle(size_t i) const {
        const size_t x = i % size_t(size[0]), y = i / size_t(size[0]) % size_t(size[1]), z = i / size_t(size[0]) / size_t(size[1]);
        return {(float(low[0] + int(x)) + .5f) * cell, (float(low[1] + int(y)) + .5f) * cell, (float(low[2] + int(z)) + .5f) * cell};
    }
    // The part of the light that comes through from a place, 0 to 1. way has the length 1. sent: gets the light of the leaves.
    float through(Vec3 from, Vec3 way, float most, Color* sent = nullptr) const {
        float left = 1, at = 0;
        if (empty())
            return left;
        for (int k = 0; k < 3; k++) { // The part of the way that is in the region.
            const float a = float(low[k]) * cell - (&from.x)[k], b = float(low[k] + size[k]) * cell - (&from.x)[k], w = (&way.x)[k];
            if (std::abs(w) < 1e-6f) {
                if (a > 0 || b < 0)
                    return left;
                continue;
            }
            at = std::max(at, std::min(a / w, b / w)), most = std::min(most, std::max(a / w, b / w));
        }
        if (at >= most)
            return left;
        int cube[3], step[3];
        float next[3], wide[3];
        for (int k = 0; k < 3; k++) {
            const float w = (&way.x)[k], p = ((&from.x)[k] + w * at) / cell;
            cube[k] = std::clamp(int(std::floor(p)) - low[k], 0, size[k] - 1), step[k] = w < 0 ? -1 : 1;
            wide[k] = std::abs(w) < 1e-6f ? INFINITY : cell / std::abs(w);
            next[k] = std::abs(w) < 1e-6f ? INFINITY : (float(low[k] + cube[k] + (w > 0)) * cell - (&from.x)[k]) / w;
        }
        while (at < most) {
            const int k = next[0] < next[1] ? (next[0] < next[2] ? 0 : 2) : next[1] < next[2] ? 1 : 2;
            const float to = std::min(next[k], most);
            const size_t i = index(cube[0], cube[1], cube[2]);
            if (dense[i] > 0 && to > at) {
                const float keeps = std::exp(-dense[i] * (to - at));
                if (sent)
                    *sent = *sent + glow[i] * (left * (1 - keeps));
                if ((left *= keeps) < .005f)
                    return 0;
            }
            at = std::max(at, to), next[k] += wide[k], cube[k] += step[k];
            if (cube[k] < 0 || cube[k] >= size[k])
                break;
        }
        return left;
    }
};
} // namespace engine
