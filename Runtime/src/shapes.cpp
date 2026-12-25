// The shapes that the components Blend, Stairs and Building make. All are in the world, as for pathMesh.
#include "internal.hpp"
#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
#include <engine/surface.hpp>
#include <functional>
namespace engine {
namespace {
Vec3 through(Vec3 p, const Matrix& m) {
    const auto v = bx::mul(bx::Vec3{p.x, p.y, p.z}, m.m);
    return {v.x, v.y, v.z};
}
// The size of an object's box, and its place without that size.
std::pair<Vec3, Matrix> boxOf(const Matrix& pose) {
    float size[3];
    Matrix rigid = pose;
    for (int k = 0; k < 3; k++) {
        size[k] = std::max(length(Vec3{pose.m[4 * k], pose.m[4 * k + 1], pose.m[4 * k + 2]}), 1e-4f);
        for (int r = 0; r < 3; r++)
            rigid.m[4 * k + r] /= size[k];
    }
    return {{size[0], size[1], size[2]}, rigid};
}
struct Blocks { // Collects shapes with flat sides. A picture covers `tile` meters.
    float tile;
    std::vector<LitVertex> out{};
    void side(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 outward) {
        const Vec3 n = unit(cross(c - a, d - b), {0, 0, 0});
        if (length(n) < .5f)
            return;
        if (dot(n, outward) < 0)
            return side(d, c, b, a, outward);
        const Vec3 size{std::abs(n.x), std::abs(n.y), std::abs(n.z)};
        for (auto p : {a, b, c, a, c, d}) {
            LitVertex v{};
            v.pos = p, v.normal = n;
            v.u = (size.x > size.y && size.x > size.z ? p.z : p.x) / tile, v.v = (size.y >= size.x && size.y >= size.z ? p.z : -p.y) / tile;
            out.push_back(v);
        }
    }
    void block(const Vec3 (&p)[8]) { // The lower four around it, and then those over them.
        Vec3 middle{};
        for (auto& c : p)
            middle += c * .125f;
        for (auto [a, b, c, d] : {std::array{0, 1, 2, 3}, {4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}})
            side(p[a], p[b], p[c], p[d], (p[a] + p[b] + p[c] + p[d]) * .25f - middle);
    }
    void box(Vec3 a, Vec3 b) {
        if (b.x - a.x < 1e-4f || b.y - a.y < 1e-4f || b.z - a.z < 1e-4f)
            return;
        block({{a.x, a.y, a.z}, {b.x, a.y, a.z}, {b.x, a.y, b.z}, {a.x, a.y, b.z}, {a.x, b.y, a.z}, {b.x, b.y, a.z}, {b.x, b.y, b.z}, {a.x, b.y, b.z}});
    }
    void beam(Vec3 a, Vec3 b, float thick) {
        const Vec3 way = unit(b - a), right = unit(cross({0, 1, 0}, way), {1, 0, 0}) * (thick / 2), up = cross(way, right);
        block({a - right - up, a + right - up, b + right - up, b - right - up, a - right + up, a + right + up, b + right + up, b - right + up});
    }
    std::vector<LitVertex> placed(const Matrix& rigid) {
        const Vec3 zero = through({}, rigid);
        for (auto& v : out)
            v.pos = through(v.pos, rigid), v.normal = through(v.normal, rigid) - zero;
        computeTangents(out);
        return std::move(out);
    }
};
// Straight stairs that go up along z. at: the lowest corner.
void flight(Blocks& to, Vec3 at, float width, float height, float run, int steps, float thick) { // thick 0: full down to the ground.
    for (int i = 0; i < steps; i++) {
        const float top = height * float(i + 1) / float(steps), low = thick > 0 ? std::max(0.f, top - thick) : 0;
        to.box(at + Vec3{0, low, run * float(i) / float(steps)}, at + Vec3{width, top, run * float(i + 1) / float(steps)});
    }
}
struct Walls {
    float height, window, wall, pitch, tile;
    bool door, stairs;
    explicit Walls(const Component& c)
        : height(valueOf(c, "floor", 3)), window(valueOf(c, "window", 2.5f)), wall(valueOf(c, "wall", .25f)), pitch(valueOf(c, "pitch", 35) * pi / 180), tile(std::max(.05f, valueOf(c, "tile", 2))), door(valueOf(c, "door", 1) > 0), stairs(valueOf(c, "stairs", 1) > 0) {}
};
} // namespace
std::vector<LitVertex> stairsMesh(const Component& c, const Matrix& pose) {
    const auto [size, rigid] = boxOf(pose);
    Blocks to{std::max(.05f, valueOf(c, "tile", 2))};
    const int steps = std::clamp(int(std::lround(size.y / std::max(valueOf(c, "step", .18f), .02f))), 1, 1000);
    const float turn = valueOf(c, "turn", 0) * pi / 180, thick = valueOf(c, "full", 0) > 0 ? 0 : std::max(.12f, 1.5f * size.y / float(steps));
    const bool rail = valueOf(c, "rail", 1) > 0;
    const Vec3 half = size * .5f;
    auto edge = [&](float part, bool right, float in) { // Where the rail is, along the way up.
        const float y = size.y * part - half.y;
        if (!turn)
            return Vec3{(right ? 1.f : -1.f) * (half.x - in), y, size.z * part - half.z};
        const float r = right ? half.x - in : half.x * .12f;
        return Vec3{std::sin(turn * part) * r, y, std::cos(turn * part) * r * size.z / size.x};
    };
    if (!turn)
        flight(to, half * -1, size.x, size.y, size.z, steps, thick);
    else {
        for (int i = 0; i < steps; i++) {
            const float a = float(i) / float(steps), b = float(i + 1) / float(steps), top = size.y * b - half.y, low = thick > 0 ? std::max(-half.y, top - thick) : -half.y;
            Vec3 p[8]{edge(a, false, 0), edge(a, true, 0), edge(b, true, 0), edge(b, false, 0)};
            for (int k = 0; k < 4; k++)
                p[k + 4] = p[k], p[k].y = low, p[k + 4].y = top;
            to.block(p);
        }
        const float r = half.x * .13f, deep = r * size.z / size.x;
        to.box({-r, -half.y, -deep}, {r, half.y + (rail ? 1 : 0), deep}); // The post in the middle.
    }
    if (rail)
        for (bool right : {false, true}) {
            if (turn && !right)
                continue;
            const int posts = std::max(1, steps / (turn ? 1 : 3));
            for (int i = 0; i <= posts; i++) {
                const Vec3 foot = edge(float(i) / float(posts), right, .05f);
                to.box(foot - Vec3{.02f, 0, .02f}, foot + Vec3{.02f, .9f, .02f});
                if (i < posts)
                    to.beam(foot + Vec3{0, .9f, 0}, edge(float(i + 1) / float(posts), right, .05f) + Vec3{0, .9f, 0}, .06f);
            }
        }
    return to.placed(rigid);
}
std::vector<LitVertex> buildingMesh(const Component& c, int part, const Matrix& pose) {
    enum { Outer, Roof, Glass, Inner };
    const Walls w(c);
    const auto [size, rigid] = boxOf(pose);
    Blocks to{w.tile};
    const Vec3 half = size * .5f;
    const int floors = std::clamp(int(std::lround(size.y / w.height)), 1, 200);
    const float tall = size.y / float(floors), wall = std::min({w.wall, half.x * .5f, half.z * .5f});
    if (part == Outer || part == Glass)
        for (int side = 0; side < 4; side++) { // The front, which looks to -z, the back, the left and the right.
            const bool along = side < 2;
            const float whole = along ? size.x : size.z - 2 * wall, start = -whole / 2;
            const int bays = std::clamp(int(std::lround(whole / w.window)), 1, 500);
            const float bay = whole / float(bays);
            auto put = [&](float a, float b, float low, float high, float out, float in) { // out and in: from the outer side.
                const float face = along ? half.z : half.x, sign = side % 2 ? 1.f : -1.f, near_ = sign * (face - out), far_ = sign * (face - in);
                const float lowest = std::min(near_, far_), highest = std::max(near_, far_);
                along ? to.box({a, low, lowest}, {b, high, highest}) : to.box({lowest, low, a}, {highest, high, b});
            };
            for (int f = 0; f < floors; f++)
                for (int i = 0; i < bays; i++) {
                    const bool door = w.door && side == 0 && f == 0 && i == bays / 2;
                    const float low = -half.y + tall * float(f), middle = start + bay * (float(i) + .5f), open = std::min(bay * .7f, door ? 1.1f : 1.6f) / 2;
                    const float sill = low + (door ? 0 : tall * .3f), top = low + (door ? std::min(2.2f, tall * .85f) : tall * .78f);
                    if (part == Glass) {
                        if (!door)
                            put(middle - open, middle + open, sill, top, wall * .5f - .015f, wall * .5f + .015f);
                        continue;
                    }
                    put(middle - bay / 2, middle - open, low, low + tall, 0, wall), put(middle + open, middle + bay / 2, low, low + tall, 0, wall);
                    put(middle - open, middle + open, low, sill, 0, wall), put(middle - open, middle + open, top, low + tall, 0, wall);
                }
        }
    else if (part == Roof) {
        constexpr float over = .35f, thick = .18f;
        if (w.pitch < .02f) {
            to.box({-half.x - over, half.y, -half.z - over}, {half.x + over, half.y + thick, half.z + over});
        } else { // The ridge goes along the longer side.
            const bool along = size.x >= size.z;
            const float wide = along ? half.z : half.x, far0 = along ? half.x : half.z, rise = std::tan(w.pitch), up = wide * rise, drop = over * rise, high = thick / std::cos(w.pitch);
            auto at = [&](float a, float b, float y) { return along ? Vec3{a, y, b} : Vec3{b, y, a}; };
            for (float s : {-1.f, 1.f}) {
                Vec3 p[8]{at(-far0 - over, s * (wide + over), half.y - drop), at(far0 + over, s * (wide + over), half.y - drop), at(far0 + over, 0, half.y + up), at(-far0 - over, 0, half.y + up)};
                for (int k = 0; k < 4; k++)
                    p[k + 4] = p[k] + Vec3{0, high, 0};
                to.block(p);
                const float out = s * far0, in = s * (far0 - wall); // The wall under the ridge.
                to.block({at(out, -wide, half.y), at(out, wide, half.y), at(in, wide, half.y), at(in, -wide, half.y), at(out, 0, half.y + up), at(out, 0, half.y + up), at(in, 0, half.y + up), at(in, 0, half.y + up)});
            }
        }
    } else if (part == Inner) {
        const Vec3 in{half.x - wall, half.y, half.z - wall};
        constexpr float thick = .2f, broad = 1.1f, space = 1;
        const int steps = std::max(1, int(std::ceil(tall / .19f)));
        const float run = float(steps) * .27f, from = -in.z + space;
        const bool climbs = w.stairs && floors > 1 && 2 * in.z > run + 2 * space && 2 * in.x > broad + 1;
        to.box({-in.x, -half.y, -in.z}, {in.x, -half.y + .04f, in.z}); // Thin, so that the door has no step.
        for (int f = 1; f <= floors; f++) {
            const float top = -half.y + tall * float(f), low = top - thick;
            if (climbs && f < floors) {
                to.box({-in.x + broad, low, -in.z}, {in.x, top, in.z});
                to.box({-in.x, low, -in.z}, {-in.x + broad, top, from}), to.box({-in.x, low, from + run}, {-in.x + broad, top, in.z});
                flight(to, {-in.x, top - tall, from}, broad, tall, run, steps, .3f);
            } else
                to.box({-in.x, low, -in.z}, {in.x, top, in.z});
        }
    }
    return to.placed(rigid);
}
namespace {
struct Solid { // One shape of a Blend, as the distance to it. After Inigo Quilez, "Distance functions" (iquilezles.org). The code is our own.
    enum { Box, Ball, Pillar } kind;
    Vec3 half, low, high; // low and high: around it, in the world.
    Matrix back;          // From the world to it, in meters.
    bool hole;
    float to(Vec3 at) const {
        const Vec3 p = through(at, back), a{std::abs(p.x), std::abs(p.y), std::abs(p.z)};
        if (kind == Ball) {
            const float one = length({p.x / half.x, p.y / half.y, p.z / half.z}), two = length({p.x / (half.x * half.x), p.y / (half.y * half.y), p.z / (half.z * half.z)});
            return two > 1e-6f ? one * (one - 1) / two : -std::min({half.x, half.y, half.z});
        }
        if (kind == Pillar) {
            const float round = (std::hypot(p.x / half.x, p.z / half.z) - 1) * std::min(half.x, half.z), up = a.y - half.y;
            return std::min(std::max(round, up), 0.f) + std::hypot(std::max(round, 0.f), std::max(up, 0.f));
        }
        const Vec3 q = a - half;
        return length({std::max(q.x, 0.f), std::max(q.y, 0.f), std::max(q.z, 0.f)}) + std::min(std::max({q.x, q.y, q.z}), 0.f);
    }
};
float hashed(int x, int y, int z) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(z) * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return float((h ^ (h >> 16)) & 0xffff) / 65535.f;
}
float bumps(Vec3 p) { // -1 to 1.
    float sum = 0, part = .6f;
    for (int octave = 0; octave < 3; octave++, p = p * 2.1f, part *= .5f) {
        const int x = int(std::floor(p.x)), y = int(std::floor(p.y)), z = int(std::floor(p.z));
        const float u = ease(p.x - float(x)), v = ease(p.y - float(y)), w = ease(p.z - float(z));
        auto row = [&](int b, int c) { return mix(hashed(x, y + b, z + c), hashed(x + 1, y + b, z + c), u); };
        sum += part * (2 * mix(mix(row(0, 0), row(1, 0), v), mix(row(0, 1), row(1, 1), v), w) - 1);
    }
    return sum;
}
} // namespace
std::vector<LitVertex> blendMesh(const Level& level, std::span<const Matrix> poses, size_t object) {
    auto& c = *findComponent(level.objects[object], "Blend");
    const float soft = std::max(valueOf(c, "smooth", .5f), 0.f), rough = valueOf(c, "rough", 0), grain = std::max(valueOf(c, "size", 1), .01f), tile = std::max(valueOf(c, "tile", 2), .05f);
    std::vector<Solid> all;
    Vec3 low{INFINITY, INFINITY, INFINITY}, high = low * -1;
    for (size_t i = object + 1; i < level.objects.size(); i++) {
        auto& o = level.objects[i];
        if (o.parent != int(object) || !o.visible || !isHole(level, i))
            continue;
        const auto [size, rigid] = boxOf(poses[i]);
        Solid s{o.model == "@box" ? Solid::Box : o.model == "@cylinder" ? Solid::Pillar : Solid::Ball, size * .5f};
        if (o.model == "@bean")
            s.half.y = size.y;
        bx::mtxInverse(s.back.m, rigid.m);
        const Vec3 at{rigid.m[12], rigid.m[13], rigid.m[14]};
        const Vec3 reach{std::abs(rigid.m[0]) * s.half.x + std::abs(rigid.m[4]) * s.half.y + std::abs(rigid.m[8]) * s.half.z, std::abs(rigid.m[1]) * s.half.x + std::abs(rigid.m[5]) * s.half.y + std::abs(rigid.m[9]) * s.half.z,
                         std::abs(rigid.m[2]) * s.half.x + std::abs(rigid.m[6]) * s.half.y + std::abs(rigid.m[10]) * s.half.z};
        s.low = at - reach, s.high = at + reach, s.hole = o.name.starts_with("Hole");
        if (!s.hole)
            low = {std::min(low.x, s.low.x), std::min(low.y, s.low.y), std::min(low.z, s.low.z)}, high = {std::max(high.x, s.high.x), std::max(high.y, s.high.y), std::max(high.z, s.high.z)};
        all.push_back(s);
    }
    std::ranges::stable_partition(all, [](auto& s) { return !s.hole; });
    if (all.empty() || all.front().hole)
        return {};
    const float most = std::max({high.x - low.x, high.y - low.y, high.z - low.z}), cell = std::max((most + 2 * rough) / std::clamp(valueOf(c, "detail", 40), 4.f, 128.f), 1e-3f);
    const float beside = rough + soft / 4 + 1.5f * cell; // Smooth corners grow by a quarter of their size.
    low = low - Vec3{beside, beside, beside}, high = high + Vec3{beside, beside, beside};
    auto distance = [&](Vec3 p) {
        float d = 1e9f;
        for (auto& s : all) {
            const Vec3 away{std::max({s.low.x - p.x, p.x - s.high.x, 0.f}), std::max({s.low.y - p.y, p.y - s.high.y, 0.f}), std::max({s.low.z - p.z, p.z - s.high.z, 0.f})};
            const float far0 = length(away); // To its box: at most the distance to it.
            if (s.hole ? far0 > soft + std::max(-d, 0.f) : far0 > std::max(d, 0.f) + soft + 3 * cell && d < 1e8f)
                continue;
            const float mine = s.hole ? -s.to(p) : s.to(p), h = soft > 0 ? std::max(soft - std::abs(d - mine), 0.f) / soft : 0, round = h * h * soft * .25f;
            d = s.hole ? std::max(d, mine) + round : std::min(d, mine) - round;
        }
        return rough > 0 && std::abs(d) < rough + 2 * cell ? d + rough * bumps(p * (1 / grain)) : d;
    };
    const int nx = int(std::ceil((high.x - low.x) / cell)) + 1, ny = int(std::ceil((high.y - low.y) / cell)) + 1, nz = int(std::ceil((high.z - low.z) / cell)) + 1;
    auto corner = [&](int x, int y, int z) { return low + Vec3{float(x), float(y), float(z)} * cell; };
    auto index = [&](int x, int y, int z) { return size_t((z * ny + y) * nx + x); };
    std::vector<float> field(size_t(nx) * size_t(ny) * size_t(nz));
    for (int z = 0; z < nz; z++)
        for (int y = 0; y < ny; y++)
            for (int x = 0; x < nx; x++)
                field[index(x, y, z)] = distance(corner(x, y, z));
    // Surface nets (Gibson 1998): one point in each cell that the surface goes through, and four of them around each edge that it cuts.
    std::vector<int> of(field.size(), -1);
    std::vector<LitVertex> points;
    for (int z = 0; z + 1 < nz; z++)
        for (int y = 0; y + 1 < ny; y++)
            for (int x = 0; x + 1 < nx; x++) {
                float v[8];
                for (int k = 0; k < 8; k++)
                    v[k] = field[index(x + (k & 1), y + (k >> 1 & 1), z + (k >> 2))];
                Vec3 sum{};
                int cuts = 0;
                for (int a = 0; a < 8; a++)
                    for (int bit : {1, 2, 4})
                        if (const int b = a | bit; b != a && (v[a] < 0) != (v[b] < 0)) {
                            const float t = v[a] / (v[a] - v[b]);
                            sum += Vec3{float(a & 1) + (bit == 1 ? t : 0), float(a >> 1 & 1) + (bit == 2 ? t : 0), float(a >> 2) + (bit == 4 ? t : 0)}, cuts++;
                        }
                if (!cuts)
                    continue;
                LitVertex p{};
                p.pos = corner(x, y, z) + sum * (cell / float(cuts));
                const float e = cell * .5f;
                p.normal = unit({distance(p.pos + Vec3{e, 0, 0}) - distance(p.pos - Vec3{e, 0, 0}), distance(p.pos + Vec3{0, e, 0}) - distance(p.pos - Vec3{0, e, 0}), distance(p.pos + Vec3{0, 0, e}) - distance(p.pos - Vec3{0, 0, e})}, {0, 1, 0});
                of[index(x, y, z)] = int(points.size()), points.push_back(p);
            }
    std::vector<LitVertex> out;
    for (int z = 1; z + 1 < nz; z++)
        for (int y = 1; y + 1 < ny; y++)
            for (int x = 1; x + 1 < nx; x++)
                for (int axis = 0; axis < 3; axis++) {
                    const bool in = field[index(x, y, z)] < 0;
                    if (in == (field[index(x + (axis == 0), y + (axis == 1), z + (axis == 2))] < 0))
                        continue;
                    int ring[4];
                    for (int k = 0; k < 4; k++) { // The cells around the edge.
                        const int a = k == 1 || k == 2, b = k >= 2;
                        ring[k] = axis == 0 ? of[index(x, y - a, z - b)] : axis == 1 ? of[index(x - b, y, z - a)] : of[index(x - a, y - b, z)];
                    }
                    if (std::ranges::any_of(ring, [](int i) { return i < 0; }))
                        continue;
                    for (int k : in ? std::array{0, 1, 2, 0, 2, 3} : std::array{0, 2, 1, 0, 3, 2})
                        out.push_back(points[size_t(ring[k])]);
                }
    for (size_t i = 0; i + 2 < out.size(); i += 3) { // The picture comes from the side that each triangle faces most.
        const Vec3 n = cross(out[i + 1].pos - out[i].pos, out[i + 2].pos - out[i].pos), size{std::abs(n.x), std::abs(n.y), std::abs(n.z)};
        for (size_t k = i; k < i + 3; k++) {
            auto& v = out[k];
            v.u = (size.x > size.y && size.x > size.z ? v.pos.z : v.pos.x) / tile, v.v = (size.y >= size.x && size.y >= size.z ? v.pos.z : -v.pos.y) / tile;
        }
    }
    computeTangents(out);
    return out;
}
} // namespace engine
