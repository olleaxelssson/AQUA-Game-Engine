#pragma once
// The island and what stands on it. Meshes are made in code; every bought thing is an object with its own pose.
#include "rules.h"
#include <engine/math.hpp>
#include <engine/studio.hpp>
#include <random>
namespace firstlight {
using namespace engine;
// Colours are written as sRGB, the way colour pickers show them. The renderer wants linear light.
inline Color linear(Color c) { return {std::pow(c.r, 2.2f), std::pow(c.g, 2.2f), std::pow(c.b, 2.2f)}; }
inline Material paint(Color c, float rough, Color glow = 0x000000) {
    Material m;
    m.color = linear(c);
    m.roughness = rough;
    m.metallic = 0;
    m.emissive = glow;
    return m;
}
struct Shape {
    std::vector<LitVertex> v;
    void face(Vec3 a, Vec3 b, Vec3 c, Vec3 inside) { // Flat, facing away from inside.
        Vec3 n = cross(b - a, c - a);
        if (length(n) < 1e-7f)
            return;
        n = unit(n);
        if (dot(n, a - inside) < 0)
            n = -n, std::swap(b, c);
        for (Vec3 p : {a, b, c})
            v.push_back({p, n});
    }
    struct Ring {
        float r, y;
    };
    // Stacked rings around the Y axis. A radius of 0 makes a point.
    void lathe(std::initializer_list<Ring> rings, int sides, Vec3 at = {}) {
        const Ring* low = nullptr;
        for (auto& high : rings) {
            for (int i = 0; low && i < sides; i++) {
                auto p = [&](const Ring& k, int j) { return at + Vec3{std::cos(j * 2 * pi / sides) * k.r, k.y, std::sin(j * 2 * pi / sides) * k.r}; };
                Vec3 inside = at + Vec3{0, (low->y + high.y) / 2, 0};
                // A flat ring has no inside of its own: take a point below its top or above its bottom.
                if (low->y == high.y)
                    inside.y += low->r > high.r ? -1.f : 1.f;
                face(p(*low, i), p(*low, i + 1), p(high, i + 1), inside);
                face(p(*low, i), p(high, i + 1), p(high, i), inside);
            }
            low = &high;
        }
    }
    void box(Vec3 c, Vec3 h) {
        for (int axis = 0; axis < 3; axis++)
            for (float s : {-1.f, 1.f}) {
                auto p = [&](float a, float b) {
                    float k[3];
                    k[axis] = s, k[(axis + 1) % 3] = a, k[(axis + 2) % 3] = b;
                    return c + Vec3{k[0] * h.x, k[1] * h.y, k[2] * h.z};
                };
                face(p(-1, -1), p(1, -1), p(1, 1), c);
                face(p(-1, -1), p(1, 1), p(-1, 1), c);
            }
    }
};
struct Scenery {
    static constexpr int caps[6] = {40, 24, 26, 9, 5, 4}; // shortcut: more of a kind only shows as a number.
    static constexpr int sparks = 60;
    static constexpr Vec3 heart{0, 3.1f, 0};
    struct Thing {
        size_t first; // Its objects follow each other.
        int parts;
        Vec3 at;
        float turn, size, grown = 0;
    };
    struct Spark {
        Vec3 p, v;
        float life = 0;
    };
    Level level;
    std::vector<Matrix> poses;
    std::vector<Thing> things[6];
    std::vector<std::pair<size_t, Vec3>> rocks;
    std::array<Spark, sparks> spark;
    size_t crystal = 0, star = 0, firstSpark = 0;
    int nextSpark = 0, tone = -1;
    float beat = 0, time = 0;
    std::mt19937 random{7};

    size_t place(const std::string& mesh, const Material& m, Vec3 at = {}, float turn = 0, float size = 1, bool cast = true) {
        Object o;
        o.name = mesh;
        o.model = "@firstlight/" + mesh;
        o.material = m;
        o.cast = cast;
        level.objects.push_back(o);
        poses.push_back(pose(at, Quat::axis({0, 1, 0}, turn), {size, size, size}));
        return poses.size() - 1;
    }
    float uniform(float a, float b) { return std::uniform_real_distribution<float>(a, b)(random); }
    static float ground(float r) { return .35f * std::max(0.f, 1 - r / 5); } // A low rise under the crystal.
    void island(Shape& grass, Shape& stone, float radius, float depth, Vec3 at) {
        constexpr int sides = 40, rings = 7;
        std::vector<float> edge(sides), dent(sides * rings);
        for (int i = 0; i < sides; i++)
            edge[i] = radius * (1 + .06f * std::sin(i * 2 * pi / sides * 3 + 1) + uniform(-.035f, .035f));
        for (float& d : dent)
            d = uniform(.86f, 1.12f);
        auto top = [&](int i, float k) {
            i %= sides;
            float r = edge[i] * k;
            return at + Vec3{std::cos(i * 2 * pi / sides) * r, radius > 6 ? ground(r) : 0, std::sin(i * 2 * pi / sides) * r};
        };
        auto under = [&](int i, int ring) {
            if (!ring)
                return top(i, 1) + Vec3{0, -.35f, 0};
            float k = float(ring) / rings, r = edge[i % sides] * std::pow(1 - k, .75f) * dent[(i % sides) + (ring - 1) * sides];
            return at + Vec3{std::cos(i * 2 * pi / sides) * r, -.35f - depth * k, std::sin(i * 2 * pi / sides) * r};
        };
        for (int i = 0; i < sides; i++) {
            for (int j = 0; j < 8; j++) {
                float a = j / 8.f, b = (j + 1) / 8.f;
                grass.face(top(i, a), top(i, b), top(i + 1, b), at + Vec3{0, -9, 0});
                grass.face(top(i, a), top(i + 1, b), top(i + 1, a), at + Vec3{0, -9, 0});
            }
            Vec3 in = at + Vec3{0, -depth * .3f, 0};
            grass.face(top(i, 1), top(i + 1, 1), under(i, 0), in);
            grass.face(under(i, 0), top(i + 1, 1), under(i + 1, 0), in);
            for (int r = 0; r < rings; r++) {
                stone.face(under(i, r), under(i + 1, r), under(i, r + 1), in);
                stone.face(under(i, r + 1), under(i + 1, r), under(i + 1, r + 1), in);
            }
        }
    }
    static Vec3 islet(int i) {
        float a = .5f + i * 1.37f;
        return {std::cos(a) * (20.5f + i % 2 * 3), -1.5f + i % 3 * 1.4f, std::sin(a) * (20.5f + i % 2 * 3)};
    }
    void build(Lighting& gpu, Jobs& jobs) {
        std::map<std::string, Shape> s;
        island(s["grass"], s["stone"], 13.5f, 11, {});
        island(s["isletGrass"], s["isletStone"], 2.6f, 4, {});
        s["path"].lathe({{3.2f, .16f}, {3.2f, .34f}, {2.2f, .42f}, {2.2f, .3f}}, 28);
        s["plinth"].lathe({{1.5f, 0}, {1.35f, .7f}, {1, .8f}, {.8f, 1.25f}, {0, 1.25f}}, 8);
        s["crystal"].lathe({{0, -1.5f}, {.78f, -.35f}, {.7f, .5f}, {0, 1.6f}}, 6);
        s["ember"].lathe({{0, -1}, {1, 0}, {0, 1}}, 6);
        s["post"].lathe({{.13f, 0}, {.07f, .15f}, {.05f, 1.15f}, {.2f, 1.2f}, {.2f, 1.25f}, {0, 1.25f}}, 6);
        s["post"].lathe({{.24f, 1.6f}, {0, 1.82f}}, 6);
        s["lamp"].lathe({{.14f, 1.25f}, {.17f, 1.6f}}, 6);
        s["stem"].lathe({{.16f, 0}, {.1f, .4f}, {.12f, .75f}}, 7);
        s["cap"].lathe({{.1f, .72f}, {.55f, .62f}, {.5f, .82f}, {.28f, 1.02f}, {0, 1.1f}}, 9);
        s["mill"].lathe({{.75f, 0}, {.5f, 2.5f}, {.62f, 2.55f}, {0, 3.3f}}, 8);
        s["mill"].box({0, 2.35f, .55f}, {.1f, .1f, .25f});
        s["blades"].box({}, {.14f, .14f, .06f});
        for (int i = 0; i < 4; i++) { // Four sails in the XY plane.
            float a = i * pi / 2;
            Vec3 out{std::cos(a), std::sin(a), 0}, side{-out.y, out.x, 0};
            for (float z : {-.02f, .02f}) {
                Vec3 p = Vec3{0, 0, z} + out * .2f, q = Vec3{0, 0, z} + out * 1.75f;
                s["blades"].face(p, q, q + side * .42f, {0, 0, -z * 9});
                s["blades"].face(p, q + side * .42f, p + side * .3f, {0, 0, -z * 9});
            }
        }
        s["window"].box({0, 1.3f, .66f}, {.1f, .16f, .03f});
        s["window"].box({0, .35f, .74f}, {.16f, .33f, .03f});
        s["tower"].lathe({{.8f, 0}, {.62f, 1.6f}}, 12);
        s["tower"].lathe({{.52f, 3.1f}, {.44f, 4.4f}, {.68f, 4.45f}, {.68f, 4.6f}, {0, 4.6f}}, 12);
        s["band"].lathe({{.62f, 1.6f}, {.52f, 3.1f}}, 12);
        s["band"].lathe({{.5f, 5.35f}, {0, 5.95f}}, 12);
        s["beacon"].lathe({{.34f, 4.6f}, {.34f, 5.35f}}, 10);
        s["moon"].lathe({{0, -1}, {.38f, -.92f}, {.71f, -.71f}, {.92f, -.38f}, {1, 0}, {.92f, .38f}, {.71f, .71f}, {.38f, .92f}, {0, 1}}, 18);
        s["trunk"].lathe({{.13f, 0}, {.08f, .7f}}, 6);
        s["tree"].lathe({{.62f, .55f}, {.3f, 1.25f}, {.46f, 1.2f}, {.2f, 1.85f}, {.32f, 1.8f}, {0, 2.6f}}, 7);
        s["rock"].lathe({{0, -1}, {.8f, -.4f}, {1, .25f}, {.6f, .7f}, {0, .8f}}, 6);
        for (auto& [name, shape] : s)
            gpu.setMesh("@firstlight/" + name, shape.v);

        place("grass", paint(0x4d7a58, .95f));
        place("stone", paint(0x6a5f78, .95f));
        place("path", paint(0x9a8fa0, .9f));
        place("plinth", paint(0xb9aec2, .7f));
        crystal = place("crystal", paint(0x1a4a5a, .15f), heart);
        // Trees and boulders between the rings, clear of everything that can be bought.
        for (int i = 0; i < 26; i++) {
            float a = i * 2.39996f, r = i % 2 ? uniform(9.8f, 10.1f) : uniform(12, 12.5f);
            Vec3 at = heading(a) * r;
            float size = uniform(.7f, 1.15f), turn = uniform(0, 6);
            place("trunk", paint(0x59443f, .95f), at, turn, size);
            place("tree", paint(i % 3 ? 0x3c6b5c : 0x4f7f5a, .95f), at, turn, size);
        }
        for (int i = 0; i < 9; i++) {
            float a = uniform(0, 6.28f), r = uniform(17, 34);
            Vec3 at{std::cos(a) * r, uniform(-9, 5), std::sin(a) * r};
            rocks.push_back({place("rock", paint(0x6a5f78, .95f), at, 0, uniform(.4f, 1.3f), false), at});
        }
        auto thing = [&](int k, Vec3 at, float turn, float size, std::initializer_list<std::pair<const char*, Material>> parts) {
            things[k].push_back({level.objects.size(), int(parts.size()), at, turn, size});
            for (auto& [mesh, m] : parts)
                level.objects[place(mesh, m, at, turn, size, k != 0 && k != 5)].visible = false;
        };
        for (int i = 0; i < caps[0]; i++)
            thing(0, {uniform(2.2f, 8), uniform(1.2f, 4.6f), uniform(0, 6.28f)}, uniform(.25f, .8f), uniform(.055f, .09f), {{"ember", paint(0x201a08, .5f, Color(1, .75f, .25f) * 9)}});
        for (int i = 0; i < caps[1]; i++) { // Eight around the crystal, sixteen further out.
            float a = i < 8 ? i * pi / 4 + .39f : (i - 8) * pi / 8;
            thing(1, heading(a) * (i < 8 ? 4.1f : 7.4f), a, 1, {{"post", paint(0x3a3348, .6f)}, {"lamp", paint(0x40280c, .4f, Color(1, .55f, .18f) * 6)}});
        }
        for (int i = 0; i < caps[2]; i++) {
            float a = i * 2.39996f + .2f, r = i % 2 ? uniform(5.2f, 6.3f) : uniform(8.4f, 9.2f), size = uniform(.7f, 1.4f);
            Color glow = i % 3 == 0 ? Color(.75f, .25f, 1) : i % 3 == 1 ? Color(.15f, .7f, 1) : Color(.2f, 1, .65f);
            thing(2, heading(a) * r, a, size, {{"stem", paint(0xd9d0e0, .8f)}, {"cap", paint(0x352a50, .5f, glow * 1.3f)}});
        }
        for (int i = 0; i < caps[3]; i++) {
            float a = i * 5 % 9 * 2 * pi / 9 + .3f;
            thing(3, heading(a) * 11.1f, a, 1, {{"mill", paint(0xe6d9c4, .8f)}, {"window", paint(0x40280c, .4f, Color(1, .6f, .2f) * 5)}, {"blades", paint(0xc95f4a, .8f)}});
        }
        for (int i = 0; i < caps[4]; i++) {
            thing(4, islet(i), 0, 1, {{"isletGrass", paint(0x4d7a58, .95f)}, {"isletStone", paint(0x6a5f78, .95f)}, {"tower", paint(0xeee4d8, .7f)}, {"band", paint(0xc7493c, .6f)}, {"beacon", paint(0x40300c, .4f, Color(1, .85f, .5f) * 14)}});
        }
        for (int i = 0; i < caps[5]; i++)
            thing(5, {17 + i * 3.5f, 11.f + i % 2 * 5, i * 1.9f}, .05f + i * .012f, 1.5f + i % 3 * .5f, {{"moon", paint(0xd8dcea, .9f, Color(.6f, .7f, 1) * 1.1f)}});
        star = level.objects.size();
        for (int i = 0; i < 9; i++) // The star and its tail.
            place("ember", paint(0x202020, .5f, Color(.7f, .9f, 1) * (i ? 5.f : 16.f)), {}, 0, 1, false);
        firstSpark = level.objects.size();
        for (int i = 0; i < sparks; i++)
            place("ember", paint(0x102028, .5f, Color(.35f, .9f, 1) * 8), {}, 0, 1, false);
        level.lights.resize(8);
        level.look.bloom = .1f;
        level.shadowDistance = 60;
        daylight(0);
        gpu.request(level, jobs);
    }
    // day: 0 deep night, 1 the hour before dawn, 2 full sunrise. Returns true when the sky picture must be made again.
    bool daylight(float day) {
        struct Key {
            Color zenith, horizon, ground, sun;
            float sunlight, ambient, high;
        };
        static const Key keys[] = {{0x05060f, 0x141a36, 0x05060c, 0x8fa8ff, .35f, .5f, .8f},
                                   {0x142052, 0x5c4a86, 0x1c1a34, 0xa9b0ff, .75f, .6f, .6f},
                                   {0x2b4c9a, 0xd98a86, 0x4b3f60, 0xffc0a0, 1.6f, .7f, .35f},
                                   {0x5a92d8, 0xffd9a8, 0x8d7a80, 0xffe0b0, 4.2f, .85f, .5f}};
        float t = std::clamp(day, 0.f, 2.f) * 1.5f;
        int i = std::min(2, int(t));
        float f = t - i;
        auto& a = keys[i];
        auto& b = keys[i + 1];
        level.sunlight = mix(a.sunlight, b.sunlight, f);
        level.ambient = mix(a.ambient, b.ambient, f);
        level.sun = {.6f, mix(a.high, b.high, f), .45f};
        int step = int(day * 16); // The sky picture takes a moment to make, so it changes in steps.
        if (step == tone)
            return false;
        tone = step;
        level.zenith = mix(a.zenith, b.zenith, f);
        level.horizon = mix(a.horizon, b.horizon, f);
        level.ground = mix(a.ground, b.ground, f);
        return true;
    }
    void burst(Vec3 at, int n, float speed) {
        while (n--) {
            Vec3 d = unit({uniform(-1, 1), uniform(-.3f, 1), uniform(-1, 1)}, {0, 1, 0});
            spark[nextSpark] = {at + d * .7f, d * uniform(speed * .5f, speed), uniform(.5f, 1.1f)};
            nextSpark = (nextSpark + 1) % sparks;
        }
    }
    void hit(bool strong) {
        beat = 1;
        burst(heart, strong ? 9 : 5, strong ? 9.f : 6.f);
    }
    Vec3 eye, ahead{0, 0, 1}, right{1, 0, 0}, up{0, 1, 0}; // Of the camera. The star crosses its view.
    Vec3 starAt(const State& s, float later = 0) const {
        float t = 1 - s.star / starTime + later;
        return eye + ahead * 40 + right * mix(-27.f, 9.f, t) + up * (13 - 6 * t);
    }
    // Moves everything to the state's numbers. full: no growing, for a loaded game.
    void update(const State& s, float dt, bool full = false) {
        time += dt;
        beat *= std::exp(-dt * 7);
        for (int k = 0; k < 6; k++)
            for (int i = 0; i < caps[k]; i++) {
                Thing& a = things[k][i];
                bool there = i < s.count[k];
                if (there && !a.grown && !full && k)
                    burst(a.at + Vec3{0, 1, 0}, 3, 4);
                a.grown = there ? full ? 1 : std::min(1.f, a.grown + dt * 1.6f) : 0;
                float g = a.grown, size = a.size * (g < 1 ? ease(g) + .35f * std::sin(g * pi) : 1); // Overshoots, then settles.
                for (int j = 0; j < a.parts; j++) {
                    auto& o = level.objects[a.first + j];
                    o.visible = there && size > .001f;
                    if (!o.visible)
                        continue;
                    Vec3 at = a.at;
                    Quat q = Quat::axis({0, 1, 0}, a.turn);
                    if (k == 0) { // at: distance, height, phase. turn: speed.
                        float p = a.at.z + time * a.turn;
                        at = {std::cos(p) * a.at.x, a.at.y + .5f * std::sin(time * 1.3f + a.at.z * 5), std::sin(p) * a.at.x};
                    } else if (k == 5) {
                        float p = a.at.z + time * a.turn;
                        at = {std::cos(p) * a.at.x, a.at.y, std::sin(p) * a.at.x};
                    } else if (k == 3 && j == 2) {
                        at = at + q.rotate({0, 2.35f * size, .84f * size});
                        q = q * Quat::axis({0, 0, 1}, time * (s.surge > 0 ? 4.f : 1.1f) + i);
                    } else if (k == 4)
                        at.y += .25f * std::sin(time * .5f + i * 2);
                    poses[a.first + j] = pose(at, q, {size, size, size});
                }
            }
        for (size_t i = 0; i < rocks.size(); i++) {
            float size = .5f + .11f * i;
            poses[rocks[i].first] = pose(rocks[i].second + Vec3{0, .4f * std::sin(time * .4f + i * 1.7f), 0}, Quat::axis(unit(Vec3{1, 2, float(i % 3)}), time * .1f + i), {size, size * .8f, size});
        }
        bool surge = s.surge > 0;
        float big = 1 + .16f * beat;
        poses[crystal] = pose(heart + Vec3{0, .1f * std::sin(time * 1.4f), 0}, Quat::axis({0, 1, 0}, time * (surge ? 1.6f : .35f)), {big, big * .98f, big});
        Color glow = surge ? Color(1, .62f, .2f) : Color(.2f, .75f, 1);
        float power = .7f + .5f * sky(s) + 1.6f * beat + (surge ? .8f : 0);
        level.objects[crystal].material.emissive = glow * power;
        level.objects[crystal].material.color = surge ? linear(0x6a4520) : linear(0x1f5a70);
        // Lights: the crystal, then the first lanterns, then a moon.
        auto light = [&](int i, Vec3 at, Color c, float strength, float range) {
            auto& l = level.lights[i];
            l.type = Light::Type::Point;
            l.position = at, l.color = c, l.intensity = strength, l.range = range;
        };
        light(0, heart + Vec3{0, .4f, 0}, glow, 34 * power, 16);
        for (int i = 0; i < 6; i++) {
            auto& a = things[1][i];
            light(1 + i, a.at + Vec3{0, 1.45f, 0}, Color(1, .6f, .25f), 5 * a.grown, 5);
        }
        light(7, {-4, 9, -9}, Color(.6f, .7f, 1), s.count[5] ? 60.f : 0.f, 30);
        Vec3 head = starAt(s), back = unit(starAt(s, .01f) - head);
        for (int i = 0; i < 9; i++) {
            level.objects[star + i].visible = s.star > 0;
            float size = i ? .3f * (1 - i / 9.f) : .55f + .08f * std::sin(time * 9);
            poses[star + i] = pose(head - back * (i * .75f), Quat::axis({0, 1, 0}, time * 3), {size, size, size});
        }
        for (int i = 0; i < sparks; i++) {
            auto& p = spark[i];
            p.life -= dt;
            level.objects[firstSpark + i].visible = p.life > 0;
            if (p.life <= 0)
                continue;
            p.v = p.v * std::exp(-dt * 1.5f) + Vec3{0, -5 * dt, 0};
            p.p += p.v * dt;
            float size = .11f * std::min(1.f, p.life * 2);
            poses[firstSpark + i] = pose(p.p, {}, {size, size, size});
        }
    }
};
} // namespace firstlight
