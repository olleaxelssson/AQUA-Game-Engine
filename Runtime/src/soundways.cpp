#include "soundways.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <engine/math.hpp>
#include <queue>
namespace engine {
namespace {
using Cell = std::array<int, 3>;
uint64_t keyOf(const Cell& c) {
    uint64_t key = 0;
    for (int v : c)
        key = key << 21 | (uint64_t(v + (1 << 20)) & 0x1fffff);
    return key;
}
bool isWall(const Object& o) { // A door on a hinge is Dynamic.
    return o.body == Body::Fixed || (o.body == Body::Dynamic && std::ranges::any_of(o.joints, [](auto& j) { return j.type == BodyJoint::Type::Hinge; }));
}
} // namespace
bool SoundWays::wall(Components& world, Vec3 from, Vec3 to, size_t without) {
    const float far0 = length(to - from);
    if (far0 < 1e-3f)
        return false;
    auto hit = world.physics().raycast(from, to - from, far0, 0xffff, without);
    return hit && isWall(world.object(hit->object));
}
bool SoundWays::look(Components& world, double seconds) {
    if (objects != world.size()) {
        clear(), objects = world.size();
        for (size_t i = 0; i < objects; i++)
            if (auto& o = world.object(i); isWall(o) && !o.terrain && (o.body == Body::Dynamic || world.physics().canMove(i)))
                doors[i] = world.physics().box(i);
        cleared = seconds;
        return true;
    }
    if (seconds - cleared > 10 || seconds < cleared) // shortcut: ground that somebody digs is noticed after 10 s. Listen to Physics::reshape if that is too late.
        cells.clear(), cleared = seconds;
    bool changed = false;
    for (auto& [i, before] : doors) {
        const auto now = world.physics().box(i);
        auto far0 = [&] {
            float most = length(now->center - before->center);
            for (size_t k = 0; k < 3; k++)
                most = std::max(most, length(now->axes[k] - before->axes[k]));
            return most;
        };
        if (now.has_value() == before.has_value() && (!now || far0() < .05f))
            continue;
        for (auto& box : {before, now})
            if (box) {
                Vec3 half{size, size, size};
                for (auto& a : box->axes)
                    half = half + Vec3{std::abs(a.x), std::abs(a.y), std::abs(a.z)};
                const Vec3 low = (box->center - half) * (1 / size), high = (box->center + half) * (1 / size);
                if ((high.x - low.x) * (high.y - low.y) * (high.z - low.z) > float(cells.size()) + 1000)
                    cells.clear();
                else
                    for (int x = int(std::floor(low.x)); x <= int(high.x + 1); x++)
                        for (int y = int(std::floor(low.y)); y <= int(high.y + 1); y++)
                            for (int z = int(std::floor(low.z)); z <= int(high.z + 1); z++)
                                cells.erase(keyOf({x, y, z}));
            }
        before = now, changed = true;
    }
    return changed;
}
void SoundWays::Way::measure(Vec3 ear, Vec3 sound) {
    length = turn = 0;
    Vec3 at = ear, way{};
    auto go = [&](Vec3 to) {
        const float far0 = engine::length(to - at);
        const Vec3 next = far0 > 1e-3f ? (to - at) * (1 / far0) : way;
        if (length > 0)
            turn += std::acos(std::clamp(dot(way, next), -1.f, 1.f));
        length += far0, way = next, at = to;
    };
    for (auto& b : bends)
        go(b);
    go(sound);
}
bool SoundWays::Way::stands(Components& world, Vec3 ear, Vec3 sound, size_t object) {
    Vec3 at = ear;
    for (auto& b : bends) {
        if (wall(world, at, b))
            return false;
        at = b;
    }
    return !wall(world, sound, at, object);
}
SoundWays::Found SoundWays::find(Components& world, Vec3 ear, Vec3 sound, size_t object, float most, int flat, Way& out) {
    int rays = 1200; // In one frame.
    auto middle = [&](const Cell& c) {
        Vec3 p{(float(c[0]) + .5f) * size, (float(c[1]) + .5f) * size, (float(c[2]) + .5f) * size};
        if (flat >= 0)
            (flat == 0 ? p.x : flat == 1 ? p.y : p.z) = flat == 0 ? ear.x : flat == 1 ? ear.y : ear.z;
        return p;
    };
    auto cellOf = [](Vec3 p) { return Cell{int(std::floor(p.x / size)), int(std::floor(p.y / size)), int(std::floor(p.z / size))}; };
    auto around = [&](Vec3 p, size_t without) { // The cells beside a place that it sees.
        std::vector<Cell> seen;
        const auto c = cellOf(p);
        for (int k = 0; k < 27; k++) {
            const Cell n{c[0] + k % 3 - 1, c[1] + k / 3 % 3 - 1, c[2] + k / 9 - 1};
            if ((flat < 0 || n[size_t(flat)] == c[size_t(flat)]) && !wall(world, p, middle(n), without))
                seen.push_back(n);
        }
        return seen;
    };
    struct Known {
        Cell cell;
        uint64_t from;
        float far0;
        bool done = false;
    };
    std::unordered_map<uint64_t, Known> known;
    std::priority_queue<std::pair<float, uint64_t>, std::vector<std::pair<float, uint64_t>>, std::greater<>> next;
    auto reach = [&](const Cell& c, uint64_t from, float far0) {
        const auto key = keyOf(c);
        const float left = length(sound - middle(c));
        if (far0 + left > most)
            return;
        auto [it, fresh] = known.try_emplace(key, Known{c, from, far0});
        if (!fresh && it->second.far0 <= far0)
            return;
        it->second.from = from, it->second.far0 = far0;
        next.emplace(far0 + left, key);
    };
    for (auto& c : around(ear, SIZE_MAX))
        reach(c, 0, length(middle(c) - ear));
    std::vector<uint64_t> ends;
    for (auto& c : around(sound, object))
        ends.push_back(keyOf(c));
    std::optional<uint64_t> end;
    for (int looked = 0; !next.empty() && looked < 6000;) {
        const auto key = next.top().second;
        next.pop();
        auto& k = known.at(key);
        if (std::exchange(k.done, true))
            continue;
        looked++;
        if (std::ranges::find(ends, key) != ends.end()) {
            end = key;
            break;
        }
        const Cell c = k.cell;
        const float far0 = k.far0;
        for (size_t axis = 0; axis < 3; axis++)
            for (int way : {-1, 1}) {
                if (int(axis) == flat)
                    continue;
                Cell to = c;
                to[axis] += way;
                if (auto it = known.find(keyOf(to)); it != known.end() && it->second.done)
                    continue;
                auto& bits = cells[keyOf(way > 0 ? c : to)];
                const auto shift = axis * 2;
                if (!(bits >> shift & 1)) {
                    if ((rays -= 2) < 0)
                        return Found::Later;
                    const Vec3 a = middle(c), b = middle(to);
                    bits |= uint8_t((wall(world, a, b) || wall(world, b, a) ? 1 : 3) << shift); // Both ways: one of them can begin in a wall.
                }
                if (bits >> shift & 2)
                    reach(to, key, far0 + size);
            }
    }
    if (!end)
        return Found::No;
    std::vector<Vec3> steps{sound};
    for (auto key = *end; key; key = known.at(key).from)
        steps.push_back(middle(known.at(key).cell));
    steps.push_back(ear);
    std::ranges::reverse(steps);
    out.bends.clear();
    for (size_t at = 0; at + 1 < steps.size();) { // Straight on as far as it goes.
        size_t to = steps.size() - 1;
        while (to > at + 1 && wall(world, steps[to], steps[at], to + 1 == steps.size() ? object : SIZE_MAX))
            to--;
        if ((at = to) + 1 < steps.size())
            out.bends.push_back(steps[at]);
    }
    out.measure(ear, sound);
    return Found::Yes;
}
} // namespace engine
