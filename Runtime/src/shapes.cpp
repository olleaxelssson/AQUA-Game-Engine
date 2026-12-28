// The shapes that the components Blend, Stairs and Building make. All are in the world, as for pathMesh.
#include "internal.hpp"
#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/handshape.hpp>
#include <engine/math.hpp>
#include <engine/surface.hpp>
#include <functional>
#include <random>
#include <sstream>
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
    float height, window, wall, pitch, tile, rail;
    bool door, stairs, round;
    explicit Walls(const Component& c)
        : height(valueOf(c, "floor", 3)), window(valueOf(c, "window", 2.5f)), wall(valueOf(c, "wall", .25f)), pitch(valueOf(c, "pitch", 35) * pi / 180), tile(std::max(.05f, valueOf(c, "tile", 2))), rail(valueOf(c, "rail", 0)), door(valueOf(c, "door", 1) > 0), stairs(valueOf(c, "stairs", 1) > 0), round(valueOf(c, "round", 0) > 0) {}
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
std::vector<LitVertex> latheMesh(const Component& c, const Matrix& pose) {
    static const std::string known[]{"",
                                     "0 0  .45 0  .5 .03  .72 .15  .9 .3  .98 .42  .95 .55  .78 .7  .52 .82  .42 .89  .45 .95  .58 1  .5 1  .36 .93  .34 .87  .42 .8  .68 .68  .86 .54  .88 .42  .8 .3  .6 .15  .4 .06  0 .05",
                                     "0 0  1 0  1 .04  .9 .05  .97 .07  .9 .09  .78 .1  .76 .35  .7 .65  .64 .9  .72 .91  .75 .92  .72 .93  .9 .96  1 .965  1 1  0 1",
                                     "0 0  .4 0  .4 .1  .3 .14  .62 .3  .84 .55  .96 .8  1 1  .93 1  .88 .8  .76 .57  .55 .35  .25 .22  0 .2",
                                     "0 0  .76 0  .88 .15  .96 .32  1 .5  .96 .68  .88 .85  .76 1  .7 1  .7 .95  0 .95",
                                     "0 0  .9 0  1 .03  1 .5  .95 .58  .7 .66  .42 .74  .34 .8  .32 .93  .4 .94  .4 .98  .32 1  0 1"};
    auto read = [](std::string text) { // Pairs of how far out and how high, from below.
        std::ranges::replace(text, ',', ' ');
        std::vector<Vec3> line;
        std::istringstream in(text);
        for (float out, up; line.size() < 256 && in >> out >> up;)
            line.push_back({0, std::clamp(up, 0.f, 1.f) - .5f, std::clamp(out, 0.f, 1.f) / 2});
        return line;
    };
    const auto [size, rigid] = boxOf(pose);
    const int kind = std::clamp(int(valueOf(c, "kind", 1)), 0, 5), step = std::clamp(int(valueOf(c, "sides", 24)), 3, 128);
    auto line = read(kind ? known[kind] : c.text);
    if (line.size() < 2)
        line = read(known[1]);
    if (line.front().z > 0) // It has no holes at its ends.
        line.insert(line.begin(), {0, line.front().y, 0});
    if (line.back().z > 0)
        line.push_back({0, line.back().y, 0});
    std::ranges::reverse(line);
    const float wide = std::max(size.x, size.z), tile = std::max(.05f, valueOf(c, "tile", 1));
    std::vector<Vec3> normals; // Of each piece of the line.
    for (size_t j = 0; j + 1 < line.size(); j++) {
        const Vec3 way{0, (line[j].y - line[j + 1].y) * size.y, (line[j].z - line[j + 1].z) * wide};
        normals.push_back(unit({0, -way.z, way.y}, {0, 0, 0}));
    }
    struct Outline {
        std::vector<Vec3> points, normals;
    } outline;
    for (size_t j = 0; j < line.size(); j++) { // A sharp corner is there twice.
        const Vec3 before = normals[j ? j - 1 : 0], after = normals[std::min(j, normals.size() - 1)];
        if (dot(before, after) > (valueOf(c, "smooth", 1) > 0 ? .7f : .999f))
            outline.points.push_back(line[j]), outline.normals.push_back(unit(before + after));
        else
            outline.points.insert(outline.points.end(), 2, line[j]), outline.normals.insert(outline.normals.end(), {before, after});
    }
    // From Skylicht Engine, CLatheMesh::initLatheMesh, MIT License, Copyright (c) 2019 Skylicht Technology CO., LTD.
    // Changed: triangles without indices, pictures in meters, and the normals of a box that is not a cube. See Docs/Borrowed-code.md.
    const int numPoint = int(outline.points.size());
    const float whole = std::clamp(valueOf(c, "turn", 360), 1.f, 360.f) * pi / 180, angleStep = whole / float(step);
    const bool open = whole < 2 * pi - 1e-4f;
    const float turns = open ? wide * whole / 2 / tile : std::max(1.f, std::round(wide * pi / tile)); // All around, its ends must fit.
    std::vector<LitVertex> vb;
    float along = 0;
    for (int j = 0; j < numPoint; j++) {
        const Vec3 p = outline.points[size_t(j)], n = outline.normals[size_t(j)];
        if (j)
            along += std::hypot((p.y - outline.points[size_t(j - 1)].y) * size.y, (p.z - outline.points[size_t(j - 1)].z) * wide);
        for (int i = 0; i <= step; i++) {
            const float s = std::sin(angleStep * float(i)), co = std::cos(angleStep * float(i));
            LitVertex v{};
            v.pos = {s * p.z * size.x, p.y * size.y, co * p.z * size.z};
            v.normal = unit(Vec3{s * n.z * wide / size.x, n.y, co * n.z * wide / size.z}, {0, 1, 0});
            v.u = float(i) / float(step) * turns;
            v.v = along / tile;
            vb.push_back(v);
        }
    }
    Blocks to{tile};
    int vId = 0;
    for (int j = 0; j < numPoint - 1; j++) {
        const int c1 = step + 1;
        for (int i = 0; i < c1 - 1; i++)
            for (auto [a, b, d] : {std::array{vId + i, vId + c1 + i, vId + c1 + i + 1}, std::array{vId + i, vId + c1 + i + 1, vId + i + 1}})
                if (length(cross(vb[size_t(b)].pos - vb[size_t(a)].pos, vb[size_t(d)].pos - vb[size_t(a)].pos)) > 1e-9f)
                    to.out.insert(to.out.end(), {vb[size_t(a)], vb[size_t(b)], vb[size_t(d)]});
        vId += c1;
    }
    if (open) { // Its two flat sides: the outline, back down along the middle.
        HandShape cut{.faces = {{}}};
        for (auto& p : line)
            cut.faces[0].corners.push_back(int(cut.points.size())), cut.points.push_back({0, p.y * size.y, p.z * wide});
        const auto pieces = cut.triangles(0);
        for (float angle : {0.f, whole}) {
            const float s = std::sin(angle), co = std::cos(angle);
            const Vec3 out = unit(Vec3{co * size.z, 0, -s * size.x}) * (angle > 0 ? 1.f : -1.f);
            for (auto& t : pieces) {
                LitVertex v[3]{};
                for (size_t k = 0; k < 3; k++) {
                    const Vec3 p = line[size_t(t[k])];
                    v[k].pos = {s * p.z * size.x, p.y * size.y, co * p.z * size.z}, v[k].normal = out, v[k].u = p.z * wide / tile, v[k].v = -p.y * size.y / tile;
                }
                const Vec3 n = cross(v[1].pos - v[0].pos, v[2].pos - v[0].pos);
                if (length(n) < 1e-9f)
                    continue;
                if (dot(n, out) < 0)
                    std::swap(v[1], v[2]);
                to.out.insert(to.out.end(), v, v + 3);
            }
        }
    }
    return to.placed(rigid);
}
void railing(Blocks& to, Vec3 a, Vec3 b, float high) {
    if (high <= 0 || length(b - a) < .01f)
        return;
    const int posts = std::max(1, int(std::ceil(length(b - a))));
    for (int i = 0; i <= posts; i++) {
        const Vec3 at = a + (b - a) * (float(i) / float(posts));
        to.box(at - Vec3{.03f, 0, .03f}, at + Vec3{.03f, high, .03f});
    }
    for (float up : {.35f, .68f, 1.f})
        to.beam(a + Vec3{0, high * up, 0}, b + Vec3{0, high * up, 0}, up == 1 ? .08f : .04f);
}
std::vector<LitVertex> buildingMesh(const Component& c, int part, const Matrix& pose) {
    enum { Outer, Roof, Glass, Inner };
    const Walls w(c);
    const auto [size, rigid] = boxOf(pose);
    Blocks to{w.tile};
    const Vec3 half = size * .5f;
    const int floors = std::clamp(int(std::lround(size.y / w.height)), 1, 200);
    // The corner at the back and to +x can be missing. Then these are the inner sides, and otherwise the outer ones.
    const float lessX = std::clamp(valueOf(c, "corner_x", 0), 0.f, .8f), lessZ = std::clamp(valueOf(c, "corner_z", 0), 0.f, .8f);
    const bool corner = !w.round && lessX > .01f && lessZ > .01f;
    const float cx = corner ? half.x - size.x * lessX : half.x, cz = corner ? half.z - size.z * lessZ : half.z;
    const float tall = size.y / float(floors), wall = std::min({w.wall, half.x * .5f, half.z * .5f, (cx + half.x) * .25f, (cz + half.z) * .25f});
    constexpr int around = 48; // Straight pieces of a round building.
    auto rim = [&](float turn, float in) { return Vec3{(half.x - in) * std::sin(turn), 0, -(half.z - in) * std::cos(turn)}; }; // 0: the front.
    auto slab = [&](Vec3 a, Vec3 b) { // The part of a box that is in the building.
        if (!w.round) {
            to.box(a, {corner ? std::min(b.x, cx - wall) : b.x, b.y, b.z});
            if (corner)
                to.box({std::max(a.x, cx - wall), a.y, a.z}, {b.x, b.y, std::min(b.z, cz - wall)});
            return;
        }
        const Vec3 most{half.x - wall / 2, 0, half.z - wall / 2};
        auto cut = [&](float z) { // From and to, along x.
            const float reach = most.x * std::sqrt(std::max(0.f, 1 - z * z / (most.z * most.z)));
            return std::pair{std::clamp(a.x, -reach, reach), std::clamp(b.x, -reach, reach)};
        };
        for (int i = 0; i < around / 2; i++) {
            const float z0 = std::max(a.z, -most.z * std::cos(2 * pi * float(i) / around)), z1 = std::min(b.z, -most.z * std::cos(2 * pi * float(i + 1) / around));
            if (z1 - z0 < 1e-4f)
                continue;
            const auto [l0, r0] = cut(z0);
            const auto [l1, r1] = cut(z1);
            if (r0 - l0 + r1 - l1 > 1e-3f)
                to.block({{l0, a.y, z0}, {r0, a.y, z0}, {r1, a.y, z1}, {l1, a.y, z1}, {l0, b.y, z0}, {r0, b.y, z0}, {r1, b.y, z1}, {l1, b.y, z1}});
        }
    };
    struct Side {
        bool along; // x, or z.
        float face, from, to;
    };
    std::vector<Side> sides{{true, -half.z, -half.x, half.x}, {true, half.z, -half.x, cx}, {false, -half.x, -half.z + wall, half.z - wall}, {false, half.x, -half.z + wall, cz - wall}}; // The front looks to -z.
    if (corner)
        sides.push_back({true, cz, cx - wall, half.x}), sides.push_back({false, cx, cz, half.z - wall});
    if (part == Outer || part == Glass)
        for (size_t side = 0; side < (w.round ? 1 : sides.size()); side++) {
            const auto [along, face, from, until] = sides[side];
            const float ring = pi * (3 * (half.x + half.z) - std::sqrt((3 * half.x + half.z) * (half.x + 3 * half.z))); // Around an ellipse, as Ramanujan found.
            const float whole = w.round ? ring : until - from, start = w.round ? -whole / 2 : from;
            const int bays = std::clamp(int(std::lround(whole / w.window)), 1, 500);
            const float bay = whole / float(bays);
            auto put = [&](float a, float b, float low, float high, float out, float in) { // out and in: from the outer side.
                if (w.round) {
                    if (b - a < 1e-4f || high - low < 1e-4f)
                        return;
                    const float turn = 2 * pi / whole, front = start + bay * (float(bays / 2) + .5f);
                    const int pieces = std::max(1, int(std::ceil((b - a) * turn * around / (2 * pi) - .01f)));
                    for (int i = 0; i < pieces; i++) {
                        const float t0 = (a + (b - a) * float(i) / float(pieces) - front) * turn, t1 = (a + (b - a) * float(i + 1) / float(pieces) - front) * turn;
                        Vec3 p[8]{rim(t0, out), rim(t1, out), rim(t1, in), rim(t0, in)};
                        for (int k = 0; k < 4; k++)
                            p[k + 4] = p[k] + Vec3{0, high, 0}, p[k].y = low;
                        to.block(p);
                    }
                    return;
                }
                const float sign = side ? (side == 2 ? -1.f : 1.f) : -1.f, near_ = face - sign * out, far_ = face - sign * in;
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
        const bool flat = w.pitch < .02f;
        if (w.round) { // A disc or a cone.
            const float up = flat ? 0 : std::min(half.x, half.z) * std::tan(w.pitch), high = flat ? thick : thick / std::cos(w.pitch);
            for (int i = 0; i < around; i++) {
                auto edge = [&](int k) {
                    const Vec3 at = rim(2 * pi * float(k) / around, 0);
                    return at * (1 + over / length(at)) + Vec3{0, half.y - up * over / length(at), 0};
                };
                const Vec3 a = edge(i), b = edge(i + 1), top{0, half.y + up, 0}, rise{0, high, 0};
                to.block({a, b, top, top, a + rise, b + rise, top + rise, top + rise});
                if (flat && i % 2 == 0)
                    railing(to, rim(2 * pi * float(i) / around, .1f) + Vec3{0, half.y + thick, 0}, rim(2 * pi * float(i + 2) / around, .1f) + Vec3{0, half.y + thick, 0}, w.rail);
            }
        } else if (flat) {
            to.box({-half.x - over, half.y, -half.z - over}, {cx + over, half.y + thick, half.z + over});
            to.box({cx + over, half.y, -half.z - over}, {half.x + over, half.y + thick, cz + over});
            const float y = half.y + thick, in = .1f;
            std::vector<Vec3> corners{{in - half.x, y, in - half.z}, {half.x - in, y, in - half.z}, {half.x - in, y, cz - in}, {cx - in, y, cz - in}, {cx - in, y, half.z - in}, {in - half.x, y, half.z - in}};
            for (size_t i = 0; i < corners.size(); i++)
                railing(to, corners[i], corners[(i + 1) % corners.size()], w.rail);
        } else {
            const float rise = std::tan(w.pitch), drop = over * rise, high = thick / std::cos(w.pitch);
            // A ridge in the middle between two sides. ends: at which of its ends there is a wall under it.
            auto gable = [&](bool along, float a0, float a1, float b0, float b1, std::array<bool, 2> ends) {
                const float mid = (b0 + b1) / 2, wide = (b1 - b0) / 2, up = wide * rise, from = a0 - (ends[0] ? over : 0), until = a1 + (ends[1] ? over : 0);
                auto at = [&](float a, float b, float y) { return along ? Vec3{a, y, mid + b} : Vec3{mid + b, y, a}; };
                for (float s : {-1.f, 1.f}) {
                    Vec3 p[8]{at(from, s * (wide + over), half.y - drop), at(until, s * (wide + over), half.y - drop), at(until, 0, half.y + up), at(from, 0, half.y + up)};
                    for (int k = 0; k < 4; k++)
                        p[k + 4] = p[k] + Vec3{0, high, 0};
                    to.block(p);
                    if (!ends[s > 0])
                        continue;
                    const float out = s > 0 ? a1 : a0, in = out - s * wall;
                    to.block({at(out, -wide, half.y), at(out, wide, half.y), at(in, wide, half.y), at(in, -wide, half.y), at(out, 0, half.y + up), at(out, 0, half.y + up), at(in, 0, half.y + up), at(in, 0, half.y + up)});
                }
            };
            if (!corner) // The ridge goes along the longer side.
                size.x >= size.z ? gable(true, -half.x, half.x, -half.z, half.z, {true, true}) : gable(false, -half.z, half.z, -half.x, half.x, {true, true});
            else if (cx + half.x >= cz + half.z) // The wider wing has the higher ridge. That of the other one goes into its side.
                gable(false, -half.z, half.z, -half.x, cx, {true, true}), gable(true, (cx - half.x) / 2, half.x, -half.z, cz, {false, true});
            else
                gable(true, -half.x, half.x, -half.z, cz, {true, true}), gable(false, (cz - half.z) / 2, half.z, -half.x, cx, {false, true});
        }
    } else if (part == Inner) {
        const Vec3 in{half.x - wall, half.y, half.z - wall};
        constexpr float thick = .2f, broad = 1.1f, space = 1;
        const int steps = std::max(1, int(std::ceil(tall / .19f)));
        const float run = float(steps) * .27f, from = w.round ? -run / 2 : -in.z + space;
        // In a round one the stairs are as far to the side as there is room for them and a landing at each end.
        const float left = w.round ? -in.x * std::sqrt(std::max(0.f, 1 - std::pow((run / 2 + space) / in.z, 2.f))) : -in.x;
        const bool climbs = w.stairs && floors > 1 && 2 * in.z > run + 2 * space && (corner ? cx - wall - left : -2 * left) > broad + 1;
        slab({-in.x, -half.y, -in.z}, {in.x, -half.y + .04f, in.z}); // Thin, so that the door has no step.
        for (int f = 1; f <= floors; f++) {
            const float top = -half.y + tall * float(f), low = top - thick;
            if (climbs && f < floors) {
                slab({left + broad, low, -in.z}, {in.x, top, in.z});
                slab({left, low, -in.z}, {left + broad, top, from}), slab({left, low, from + run}, {left + broad, top, in.z});
                if (w.round)
                    slab({-in.x, low, -in.z}, {left, top, in.z}), railing(to, {left - .05f, top, from}, {left - .05f, top, from + run}, w.rail);
                flight(to, {left, top - tall, from}, broad, tall, run, steps, .3f);
                railing(to, {left + broad + .05f, top, from}, {left + broad + .05f, top, from + run}, w.rail);
                if (f == floors - 1) // Below it, the next stairs begin there.
                    railing(to, {left, top, from - .05f}, {left + broad + .05f, top, from - .05f}, w.rail);
            } else
                slab({-in.x, low, -in.z}, {in.x, top, in.z});
        }
    }
    return to.placed(rigid);
}
RoomPlan roomPlan(const Component& c, Vec3 size) {
    const float wish = std::max({valueOf(c, "square", 2), size.x / 200, size.z / 200, .25f});
    RoomPlan out{std::max(5, int(size.x / wish)), std::max(5, int(size.z / wish)), wish, {}, {}};
    out.open.resize(size_t(out.wide * out.deep));
    std::minstd_rand random(unsigned(valueOf(c, "seed", 1)) + 1);
    random.discard(3);
    auto pick = [&](int low, int high) { return low + int(random() % unsigned(std::max(1, high - low + 1))); };
    const int small = std::max(1, int(valueOf(c, "smallest", 3))), large = std::max(small, int(valueOf(c, "largest", 6))), path = std::max(1, int(valueOf(c, "corridor", 1)));
    auto dig = [&](int x0, int z0, int x1, int z1) { // Never the squares at the edge: there are walls.
        for (int z = std::max(1, z0); z <= std::min(out.deep - 2, z1); z++)
            for (int x = std::max(1, x0); x <= std::min(out.wide - 2, x1); x++)
                out.open[size_t(z * out.wide + x)] = 1;
    };
    const int most = std::max(1, int(valueOf(c, "rooms", 8)));
    for (int tries = 0; tries < most * 40 && int(out.rooms.size()) < most; tries++) {
        RoomPlan::Room r{0, 0, std::min(pick(small, large), out.wide - 2), std::min(pick(small, large), out.deep - 2)};
        if (out.rooms.empty())
            r.x = (out.wide - r.wide) / 2, r.z = (out.deep - r.deep) / 2;
        else
            r.x = pick(1, out.wide - 1 - r.wide), r.z = pick(1, out.deep - 1 - r.deep);
        if (std::ranges::any_of(out.rooms, [&](auto& o) { return r.x <= o.x + o.wide && o.x <= r.x + r.wide && r.z <= o.z + o.deep && o.z <= r.z + r.deep; }))
            continue;
        out.rooms.push_back(r);
    }
    auto join = [&](const RoomPlan::Room& a, const RoomPlan::Room& b) { // Around one corner.
        const int ax = a.x + a.wide / 2, az = a.z + a.deep / 2, bx = b.x + b.wide / 2, bz = b.z + b.deep / 2;
        const bool first = pick(0, 1);
        const int cx = first ? bx : ax, cz = first ? az : bz;
        dig(std::min(ax, cx), std::min(az, cz), std::max(ax, cx) + path - 1, std::max(az, cz) + path - 1);
        dig(std::min(bx, cx), std::min(bz, cz), std::max(bx, cx) + path - 1, std::max(bz, cz) + path - 1);
    };
    for (size_t k = 0; k < out.rooms.size(); k++) {
        auto& r = out.rooms[k];
        dig(r.x, r.z, r.x + r.wide - 1, r.z + r.deep - 1);
        if (!k)
            continue;
        auto far = [&](const RoomPlan::Room& o) { return std::abs(2 * o.x + o.wide - 2 * r.x - r.wide) + std::abs(2 * o.z + o.deep - 2 * r.z - r.deep); };
        join(*std::ranges::min_element(out.rooms.begin(), out.rooms.begin() + ptrdiff_t(k), {}, far), r); // The nearest one that has a way already.
    }
    for (int k = 0; k < int(std::lround(valueOf(c, "loops", .25f) * float(out.rooms.size()))) && out.rooms.size() > 2; k++)
        join(out.rooms[size_t(pick(0, int(out.rooms.size()) - 1))], out.rooms[size_t(pick(0, int(out.rooms.size()) - 1))]);
    if (valueOf(c, "door", 1) > 0) { // Straight in, to the first square that is open or to the room in the middle.
        const int x = out.wide / 2;
        for (int z = 0; z < out.deep && !out.at(x, z); z++)
            for (int k = 0; k < path && x + k < out.wide - 1; k++)
                out.open[size_t(z * out.wide + x + k)] = 1;
    }
    return out;
}
std::vector<LitVertex> roomsMesh(const Component& c, int part, const Matrix& pose) {
    const auto [size, rigid] = boxOf(pose);
    const auto plan = roomPlan(c, size);
    Blocks to{std::max(.05f, valueOf(c, "tile", 2))};
    const float x0 = -float(plan.wide) * plan.side / 2, z0 = -float(plan.deep) * plan.side / 2, low = -size.y / 2, high = size.y / 2, thick = std::min(.2f, size.y / 4);
    for (int z = 0; z < plan.deep; z++)
        for (int x = 0; x < plan.wide;) { // The same in a row is one block.
            auto wants = [&](int at) {
                if (plan.at(at, z) || part)
                    return part && plan.at(at, z);
                for (int k = 0; k < 9; k++) // Only where one sees it.
                    if (plan.at(at + k % 3 - 1, z + k / 3 - 1))
                        return true;
                return false;
            };
            int end = x;
            while (end < plan.wide && wants(end))
                end++;
            if (end > x)
                to.box({x0 + float(x) * plan.side, part == 2 ? high - thick : low, z0 + float(z) * plan.side}, {x0 + float(end) * plan.side, part == 1 ? low + thick : high, z0 + float(z + 1) * plan.side});
            x = std::max(end, x + 1);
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
