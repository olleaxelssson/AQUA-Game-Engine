#pragma once
// Turns a track into meshes for the engine's HDR renderer: road, rails, gates, supports, sea and rocks, plus the cars.
#include "race.h"
#include <engine/studio.hpp>
#include <random>
namespace slipline {
using engine::Color;
using engine::Material;
using engine::Matrix;
struct Mesh {
    std::vector<engine::LitVertex> v;
    void quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 na, Vec3 nb) { // a, b use na; c, d use nb.
        for (auto [p, n] : {std::pair{a, na}, {b, na}, {c, nb}, {a, na}, {c, nb}, {d, nb}})
            v.push_back({p, n});
    }
    // Flat, facing away from inside.
    void face(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 inside) {
        Vec3 n = cross(c - a, d - b);
        if (length(n) < 1e-6f)
            return;
        n = unit(n);
        if (dot(n, a + (c - a) * .5f - inside) < 0)
            n = n * -1;
        quad(a, b, c, d, n, n);
    }
    void box(Vec3 c, Vec3 r, Vec3 u, Vec3 f) { // Half extents along three axes.
        for (float s : {-1.f, 1.f}) {
            face(c + r * s - u - f, c + r * s + u - f, c + r * s + u + f, c + r * s - u + f, c);
            face(c + u * s - r - f, c + u * s + r - f, c + u * s + r + f, c + u * s - r + f, c);
            face(c + f * s - u - r, c + f * s + u - r, c + f * s + u + r, c + f * s - u + r, c);
        }
    }
    struct Section {
        float z, bottom, low, top, high; // Half width and height of the lower and upper edge.
    };
    void loft(std::initializer_list<Section> list) {
        const Section* last = nullptr;
        auto corner = [](const Section& s, int i) {
            return i == 0 ? Vec3{-s.bottom, s.low, s.z} : i == 1 ? Vec3{-s.top, s.high, s.z}
                 : i == 2 ? Vec3{s.top, s.high, s.z} : Vec3{s.bottom, s.low, s.z};
        };
        auto cap = [&](const Section& s, float z) {
            face(corner(s, 0), corner(s, 1), corner(s, 2), corner(s, 3), {0, (s.low + s.high) / 2, z});
        };
        for (auto& s : list) {
            if (!last)
                cap(s, s.z + 1);
            else
                for (int i = 0; i < 4; i++)
                    face(corner(*last, i), corner(*last, (i + 1) % 4), corner(s, (i + 1) % 4), corner(s, i),
                         {0, (s.low + s.high + last->low + last->high) / 4, (s.z + last->z) / 2});
            last = &s;
        }
        cap(*last, last->z - 1);
    }
};
inline Matrix pose(Vec3 p, Vec3 r, Vec3 u, Vec3 f) {
    Matrix m;
    const Vec3 rows[] = {r, u, f, p};
    for (int i = 0; i < 4; i++) {
        m.m[i * 4] = rows[i].x, m.m[i * 4 + 1] = rows[i].y, m.m[i * 4 + 2] = rows[i].z;
        m.m[i * 4 + 3] = i == 3 ? 1.f : 0.f;
    }
    return m;
}
// Colours are written as sRGB, the way colour pickers show them. The renderer wants linear light.
inline Material paint(Color c, float rough, float metal = 0, Color glow = 0x000000) {
    Material m;
    m.color = {std::pow(c.r, 2.2f), std::pow(c.g, 2.2f), std::pow(c.b, 2.2f)};
    m.roughness = rough;
    m.metallic = metal;
    m.emissive = glow;
    return m;
}

struct Scenery {
    engine::Level level;
    std::vector<Matrix> poses;
    size_t cars[2]{}; // First object of the player's car and of the ghost.
    Vec3 center;
    float radius = 100, sea = 0;

    void add(engine::Lighting& gpu, const std::string& name, Mesh mesh, const Material& material, bool cast = true) {
        if (mesh.v.empty())
            return;
        gpu.setMesh("@slipline/" + name, std::move(mesh.v));
        place(name, material, cast);
    }
    void place(const std::string& name, const Material& material, bool cast) {
        engine::Object o;
        o.name = name;
        o.model = "@slipline/" + name;
        o.material = material;
        o.cast = cast;
        level.objects.push_back(o);
        poses.push_back(pose({}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}));
    }
    void build(const Track& track, engine::Lighting& gpu, engine::Jobs& jobs) {
        level = {};
        poses.clear();
        level.lights.clear();
        light(track.sky);
        sea = track.floor + 3;
        road(track, gpu);
        gates(track, gpu);
        surroundings(track, gpu);
        car(gpu);
        gpu.request(level, jobs);
    }
    Color water = 0x0a4a58;
    void light(Sky sky) {
        level.shadowDistance = 170;
        if (sky == Sky::Noon) {
            level.sun = {.5f, .9f, -.35f};
            level.sunlight = 4.2f;
            level.zenith = 0x2a6fc4, level.horizon = 0xcfe4ee, level.ground = 0x4f8f9c;
            level.ambient = .75f;
            water = 0x1f7f8c;
        } else if (sky == Sky::Dusk) {
            level.sun = {-.75f, .36f, .5f};
            level.sunlight = 4;
            level.zenith = 0x34407f, level.horizon = 0xf7a877, level.ground = 0x8a5a6a;
            level.ambient = .7f;
            water = 0x3a4f7c;
        } else {
            level.sun = {.7f, .45f, .55f};
            level.sunlight = 3.4f;
            level.zenith = 0x6d93b8, level.horizon = 0xf0dfe0, level.ground = 0x86a0ae;
            level.ambient = .8f;
            water = 0x4d7f8f;
        }
    }
    void road(const Track& track, engine::Lighting& gpu) {
        constexpr int chunk = 64;
        const std::map<std::string, Material> materials{
            {"asphalt0", paint(0x4a4f60, .7f)},  {"asphalt1", paint(0x545a6d, .7f)},
            {"dirt0", paint(0xa8683c, .95f)},    {"dirt1", paint(0xb37446, .95f)},
            {"ice0", paint(0x9fd4e6, .07f)},     {"ice1", paint(0xb4deeb, .12f)},
            {"deck", paint(0xc2b49c, .85f)},     {"cream", paint(0xe6d9bf, .6f)},
            {"coral", paint(0xe0432f, .5f)},     {"boost", paint(0x201208, .5f, 0, Color(0xffa020) * 5)},
            {"board", paint(0x121a30, .6f)},     {"arrow", paint(0x201208, .5f, 0, Color(0xffc04a) * 2)}};
        auto& all = track.samples;
        auto at = [&](int i, float x, float h) { return all[i].p + all[i].r * x + all[i].u * h; };
        for (int start = 0; start + 1 < int(all.size()); start += chunk) {
            std::map<std::string, Mesh> out;
            for (int i = start; i < std::min(start + chunk, int(all.size()) - 1); i++) {
                auto &a = all[i], &b = all[i + 1];
                if (!a.road)
                    continue;
                const int n = i + 1;
                // A strip across the road between fractions of the half width, facing the surface normal.
                auto strip = [&](Mesh& m, float x0, float x1, float w0, float w1, float h) {
                    m.quad(at(i, x0 * w0 + x1, h), at(i, -x0 * w0 + x1, h), at(n, -x0 * w1 + x1, h), at(n, x0 * w1 + x1, h),
                           a.u, b.u);
                };
                const char* grounds[] = {"asphalt", "dirt", "ice"};
                strip(out[grounds[int(a.ground)] + std::to_string(i / 12 % 2)], 1, 0, a.half - .6f, b.half - .6f, 0);
                auto& curb = out[i / 4 % 2 ? "coral" : "cream"];
                for (float side : {-1.f, 1.f}) {
                    curb.quad(at(i, side * (a.half - .6f), 0), at(i, side * a.half, .05f), at(n, side * b.half, .05f),
                              at(n, side * (b.half - .6f), 0), a.u, b.u);
                    auto& deck = out["deck"];
                    deck.quad(at(i, side * a.half, .05f), at(i, side * a.half, -.9f), at(n, side * b.half, -.9f),
                              at(n, side * b.half, .05f), a.r * side, b.r * side);
                    if (a.rails) {
                        auto& rail = out[i / 6 % 2 ? "coral" : "cream"];
                        float in = a.half - .1f, on = b.half - .1f;
                        rail.quad(at(i, side * in, 0), at(i, side * in, .75f), at(n, side * on, .75f), at(n, side * on, 0),
                                  a.r * -side, b.r * -side);
                        rail.quad(at(i, side * in, .75f), at(i, side * (in + .4f), .75f), at(n, side * (on + .4f), .75f),
                                  at(n, side * on, .75f), a.u, b.u);
                        rail.quad(at(i, side * (in + .4f), .75f), at(i, side * (in + .4f), -.2f),
                                  at(n, side * (on + .4f), -.2f), at(n, side * (on + .4f), .75f), a.r * side, b.r * side);
                    }
                }
                Vec3 down = a.u * -1;
                out["deck"].quad(at(i, -a.half, -.9f), at(i, a.half, -.9f), at(n, b.half, -.9f), at(n, -b.half, -.9f), down,
                                 b.u * -1);
                if (!i || !all[i - 1].road)
                    out["deck"].box(at(i, 0, -.45f), a.r * a.half, a.u * .44f, a.f * .05f);
                if (!b.road)
                    out["deck"].box(at(n, 0, -.45f), b.r * b.half, b.u * .44f, b.f * .05f);
                if (a.ground == Ground::Asphalt && !a.boost && i % 12 < 4)
                    strip(out["cream"], .1f, 0, 1, 1, .025f);
                if (a.boost && i % 3 == 0) // Chevrons pointing forward.
                    for (float side : {-1.f, 1.f})
                        for (float x : {0.f, a.half * .5f}) {
                            float w = a.half * .4f;
                            Vec3 p = at(i, side * x, .03f), q = at(i, side * (x + w), .03f);
                            out["boost"].quad(p + a.f * 1.9f, q + a.f * .3f, q - a.f * .7f, p + a.f * .9f, a.u, a.u);
                        }
                if (std::abs(a.bend) > .0075f && a.u.y > .7f && i % 14 == 0) {
                    float side = a.bend > 0 ? -1.f : 1.f; // Outside of the bend, arrow towards the inside.
                    Vec3 c = at(i, side * (a.half + .9f), 1.9f), face = a.f * -1, along = a.r * -side;
                    out["board"].box(c, a.r * 1.25f, a.u * .8f, a.f * .08f);
                    out["board"].box(c - a.u * 1.6f, a.r * .1f, a.u * .9f, a.f * .08f);
                    for (float x : {-.75f, 0.f})
                        for (float s : {-1.f, 1.f}) {
                            Vec3 o = c + a.f * -.1f + along * x;
                            out["arrow"].quad(o + along * .65f, o + along * .3f, o + a.u * (.55f * s) - along * .05f,
                                              o + a.u * (.55f * s) + along * .3f, face, face);
                        }
                }
            }
            for (auto& [name, mesh] : out)
                add(gpu, name + "-" + std::to_string(start), std::move(mesh), materials.at(name),
                    name == "deck" || name == "coral" || name == "cream" || name == "board"); // The slab casts for the surface.
        }
    }
    void gates(const Track& track, engine::Lighting& gpu) {
        Mesh posts, glow, light, dark;
        auto arch = [&](int sample, bool finish, Mesh& accent) {
            auto& a = track.samples[sample];
            float w = a.half + .8f;
            for (float side : {-1.f, 1.f}) {
                posts.box(a.p + a.r * (side * w) + a.u * 3, a.r * .3f, a.u * 3.4f, a.f * .5f);
                accent.box(a.p + a.r * (side * (w - .34f)) + a.u * 3.2f, a.r * .06f, a.u * 2.6f, a.f * .22f);
            }
            posts.box(a.p + a.u * 6.7f, a.r * (w + .3f), a.u * .75f, a.f * .4f);
            if (finish) {
                int n = 16;
                for (int i = 0; i < n; i++)
                    for (int j = 0; j < 2; j++)
                        (i + j & 1 ? light : dark)
                            .box(a.p + a.r * (w * ((i + .5f) / n * 2 - 1)) + a.u * (6.36f + .68f * j), a.r * (w / n), a.u * .34f,
                                 a.f * .46f);
                for (int i = 0; i < 12; i++)
                    for (int j = 0; j < 3; j++) {
                        float half = a.half - .7f;
                        Vec3 c = a.p + a.r * (half * ((i + .5f) / 6 - 1)) + a.f * (j * 1.f) + a.u * .03f;
                        Vec3 r = a.r * (half / 12), f = a.f * .5f;
                        (i + j & 1 ? light : dark).quad(c - r - f, c + r - f, c + r + f, c - r + f, a.u, a.u);
                    }
            } else
                accent.box(a.p + a.u * 5.85f, a.r * w, a.u * .07f, a.f * .22f);
        };
        for (auto& g : track.gates)
            arch(g.sample, g.finish, g.finish ? light : glow);
        arch(Track::startSample + 4, false, light);
        add(gpu, "posts", posts, paint(0x141c33, .5f, .2f));
        add(gpu, "glow", glow, paint(0x04211f, .4f, 0, Color(0x20ffd0) * 3), false);
        add(gpu, "light", light, paint(0xf2e8d4, .5f, 0, Color(0xf2e8d4) * .25f));
        add(gpu, "dark", dark, paint(0x0c0f1a, .5f));
    }
    void surroundings(const Track& track, engine::Lighting& gpu) {
        auto& all = track.samples;
        Vec3 lo = all[0].p, hi = lo;
        for (auto& a : all) {
            lo = {std::min(lo.x, a.p.x), std::min(lo.y, a.p.y), std::min(lo.z, a.p.z)};
            hi = {std::max(hi.x, a.p.x), std::max(hi.y, a.p.y), std::max(hi.z, a.p.z)};
        }
        center = mix(lo, hi, .5f);
        radius = std::hypot(hi.x - lo.x, hi.z - lo.z) / 2;
        const Vec3 up{0, 1, 0}, x{1, 0, 0}, z{0, 0, 1};
        // Supports down to the sea bed, where no lower road is in the way.
        Mesh pillars;
        for (size_t i = 20; i < all.size(); i += 40) {
            auto& a = all[i];
            if (!a.road || a.u.y < .8f)
                continue;
            bool clear = true;
            for (auto& b : all)
                if (b.p.y < a.p.y - 2 && std::hypot(b.p.x - a.p.x, b.p.z - a.p.z) < b.half + 3)
                    clear = false;
            float top = a.p.y - 1.2f - a.half * std::abs(a.r.y) * .2f, bottom = sea - 4;
            Vec3 side = unit(Vec3{a.r.x, 0, a.r.z}), ahead = cross(side, up);
            if (clear) {
                pillars.box({a.p.x, (top + bottom) / 2, a.p.z}, side * 1.1f, up * ((top - bottom) / 2), ahead * .8f);
                pillars.box(a.p - a.u * 1.2f, a.r * (a.half * .7f), a.u * .35f, a.f * .9f);
                pillars.box({a.p.x, sea, a.p.z}, side * 2.4f, up * .7f, ahead * 2);
            }
        }
        add(gpu, "pillars", pillars, paint(0x8d8272, .9f));
        // Water: gently tilted normals near the track that fade into a flat sheet out to the horizon.
        Mesh water_;
        constexpr int cells = 150;
        float extent = radius + 500;
        auto wave = [&](int i, int j) {
            float u = 2.f * i / cells - 1, w = 2.f * j / cells - 1, px = center.x + u * extent, pz = center.z + w * extent;
            float fade = .07f * std::max(0.f, 1 - std::max(std::abs(u), std::abs(w)) * 1.05f);
            float nx = std::sin(px * .11f + pz * .05f) + std::sin(px * .043f - pz * .09f + 2) + .6f * std::sin(px * .21f);
            float nz = std::sin(pz * .13f - px * .04f) + std::sin(pz * .05f + px * .08f + 1) + .6f * std::sin(pz * .19f);
            return std::pair{Vec3{px, sea, pz}, unit(Vec3{nx * fade, 1, nz * fade})};
        };
        for (int i = 0; i < cells; i++)
            for (int j = 0; j < cells; j++) {
                auto [a, na] = wave(i, j);
                auto [b, nb] = wave(i + 1, j);
                auto [c, nc] = wave(i + 1, j + 1);
                auto [d, nd] = wave(i, j + 1);
                for (auto [p, n] : {std::pair{a, na}, {b, nb}, {c, nc}, {a, na}, {c, nc}, {d, nd}})
                    water_.v.push_back({p, n});
            }
        Vec3 far{center.x, sea - .6f, center.z};
        float w = 6000;
        water_.quad(far - x * w - z * w, far + x * w - z * w, far + x * w + z * w, far - x * w + z * w, up, up);
        add(gpu, "sea", water_, paint(water, .16f), false);
        // Rock islands with grassy tops, and one lighthouse, well clear of the road.
        std::mt19937 random(uint32_t(track.hash));
        auto unitRandom = [&] { return random() / 4294967296.f; };
        Mesh rock[4], grass, white, red, lamp;
        bool lighthouse = false;
        for (int k = 0; k < 90; k++) {
            float angle = unitRandom() * 6.2832f, d = std::sqrt(unitRandom()) * (radius + 420), size = 8 + unitRandom() * 26;
            float height = size * (.7f + unitRandom() * 1.5f), turn = unitRandom() * 6;
            Vec3 c{center.x + std::cos(angle) * d, sea - 3, center.z + std::sin(angle) * d};
            bool clear = true;
            for (size_t i = 0; i < all.size() && clear; i += 4)
                clear = std::hypot(all[i].p.x - c.x, all[i].p.z - c.z) > size + all[i].half + 14;
            if (!clear)
                continue;
            constexpr int sides = 9;
            Vec3 rings[4][sides];
            for (int r = 0; r < 4; r++)
                for (int s = 0; s < sides; s++) {
                    float t = r / 3.f, a = turn + s * 6.2832f / sides;
                    float reach = size * (1 - .55f * t * t) * (.8f + .4f * unitRandom());
                    rings[r][s] = c + Vec3{std::cos(a) * reach, height * t * (r == 3 ? .92f + .16f * unitRandom() : 1), std::sin(a) * reach};
                }
            Vec3 top = c + up * (height * 1.04f);
            for (int s = 0; s < sides; s++) {
                int n = (s + 1) % sides;
                for (int r = 0; r < 3; r++)
                    rock[k % 4].face(rings[r][s], rings[r][n], rings[r + 1][n], rings[r + 1][s], c + up * (height * .4f));
                grass.face(rings[3][s], rings[3][n], top, top, c);
            }
            if (!lighthouse && size > 20 && d < radius + 150) {
                lighthouse = true;
                auto tube = [&](Mesh& m, float r0, float y0, float r1, float y1) {
                    for (int s = 0; s < 14; s++) {
                        auto p = [&](int i, float r, float y) {
                            return top + Vec3{std::cos(i * 6.2832f / 14) * r, y, std::sin(i * 6.2832f / 14) * r};
                        };
                        m.face(p(s, r0, y0), p(s + 1, r0, y0), p(s + 1, r1, y1), p(s, r1, y1), top + up * ((y0 + y1) / 2));
                    }
                };
                for (int i = 0; i < 6; i++)
                    tube(i & 1 ? red : white, 3.4f - i * .25f, i * 4.f - 1, 3.15f - i * .25f, i * 4.f + 3);
                tube(lamp, 1.3f, 23, 1.3f, 25.4f);
                tube(red, 2.1f, 25.4f, .1f, 27.4f);
            }
        }
        const unsigned tones[] = {0x9a8474, 0xa89282, 0x8b7c74, 0xb09a86};
        for (int i = 0; i < 4; i++)
            add(gpu, "rock" + std::to_string(i), rock[i], paint(tones[i], .95f), false);
        add(gpu, "grass", grass, paint(track.sky == Sky::Dawn ? 0xc9d6d8 : 0x6f9440, .95f), false);
        add(gpu, "tower", white, paint(0xeee4d2, .7f));
        add(gpu, "stripes", red, paint(0xc93a2a, .6f));
        add(gpu, "lamp", lamp, paint(0x332200, .5f, 0, Color(0xffd890) * 8), false);
    }
    // An open-wheel wedge: body, canopy, dark trim, lamps, then four wheels.
    void car(engine::Lighting& gpu) {
        Mesh body, canopy, trim, lamps, wheel, rim;
        body.loft({{2.25f, .34f, .26f, .3f, .4f}, {1.2f, .5f, .22f, .42f, .66f}, {.3f, .72f, .2f, .5f, .8f}, {-.9f, .8f, .2f, .5f, .86f}, {-1.9f, .5f, .3f, .34f, .72f}});
        for (float s : {-1.f, 1.f}) {
            body.box({s * .78f, .42f, -.45f}, {.2f, 0, 0}, {0, .2f, 0}, {0, 0, .75f});
            body.box({s * .9f, .98f, -1.98f}, {.035f, 0, 0}, {0, .26f, 0}, {0, 0, .3f});
            trim.box({s * .34f, .85f, -1.9f}, {.03f, 0, 0}, {0, .2f, 0}, {0, 0, .14f});
            for (float axle : {1.38f, -1.35f})
                trim.box({s * .62f, .36f, axle}, {.34f, 0, 0}, {0, .045f, 0}, {0, 0, .07f});
            lamps.box({s * .3f, .6f, -1.92f}, {.16f, 0, 0}, {0, .045f, 0}, {0, 0, .03f});
        }
        canopy.loft({{.75f, .34f, .7f, .26f, .74f}, {.1f, .4f, .74f, .27f, 1.1f}, {-.5f, .38f, .78f, .22f, 1.1f}, {-1.1f, .24f, .76f, .12f, .84f}});
        trim.box({0, .24f, 2.12f}, {.95f, 0, 0}, {0, .035f, 0}, {0, 0, .24f});
        trim.box({0, 1.08f, -1.98f}, {.92f, 0, 0}, {0, .035f, 0}, {0, -.04f, .25f});
        trim.box({0, .19f, -.2f}, {.72f, 0, 0}, {0, .03f, 0}, {0, 0, 1.7f});
        constexpr int sides = 18;
        for (int i = 0; i < sides; i++) {
            auto p = [&](int k, float r, float x) {
                float a = k * 6.2832f / sides;
                return Vec3{x, std::cos(a) * r, std::sin(a) * r};
            };
            wheel.quad(p(i, .38f, -.17f), p(i, .38f, .17f), p(i + 1, .38f, .17f), p(i + 1, .38f, -.17f), unit(p(i, 1, 0)), unit(p(i + 1, 1, 0)));
            for (float x : {-.17f, .17f}) {
                Vec3 n{x > 0 ? 1.f : -1.f, 0, 0};
                wheel.quad(p(i, .38f, x), p(i + 1, .38f, x), p(i + 1, .24f, x), p(i, .24f, x), n, n);
                (i % 3 ? wheel : rim).quad(p(i, .24f, x * .8f), p(i + 1, .24f, x * .8f), {x * .8f, 0, 0}, {x * .8f, 0, 0}, n, n);
            }
        }
        const std::pair<const char*, Mesh*> parts[] = {{"body", &body}, {"canopy", &canopy}, {"trim", &trim}, {"lamps", &lamps}, {"wheel", &wheel}, {"rim", &rim}};
        for (auto& [name, mesh] : parts)
            gpu.setMesh(std::string("@slipline/") + name, mesh->v);
        for (int ghost = 0; ghost < 2; ghost++) {
            cars[ghost] = level.objects.size();
            Material spirit = paint(0x0a2f38, .3f, 0, Color(0x30d8ff) * .55f);
            place("body", ghost ? spirit : paint(0xf0b400, .28f, .15f), !ghost);
            place("canopy", ghost ? spirit : paint(0x0a0e18, .08f, .2f), !ghost);
            place("trim", ghost ? spirit : paint(0x11131a, .5f), !ghost);
            place("lamps", ghost ? spirit : paint(0x300000, .4f, 0, Color(0xff2010) * 2), false);
            for (int i = 0; i < 4; i++)
                place("wheel", ghost ? spirit : paint(0x0b0b0e, .85f), !ghost);
            for (int i = 0; i < 4; i++)
                place("rim", ghost ? spirit : paint(0xd8dce4, .3f, .8f), false);
        }
    }
    void setCar(bool ghost, const Car& a, const Car& b, float t, float spin, bool visible) {
        size_t first = cars[ghost];
        for (size_t i = first; i < first + 12; i++)
            level.objects[i].visible = visible;
        if (!visible)
            return;
        // A respawn moves the car: do not draw the way there.
        bool moved = length(b.p - a.p) > 5;
        Vec3 p = moved ? b.p : mix(a.p, b.p, t), u = unit(mix(a.u, b.u, moved ? 1 : t), {0, 1, 0});
        Vec3 f = unit(mix(a.f, b.f, moved ? 1 : t));
        f = unit(f - u * dot(f, u));
        Vec3 r = cross(u, f);
        float lean = b.grounded ? std::clamp(b.steer * b.speed() * .0011f, -.07f, .07f) : 0;
        Vec3 up = unit(u - r * lean), right = cross(up, f);
        for (int i = 0; i < 4; i++)
            poses[first + i] = pose(p, right, up, f);
        if (!ghost)
            level.objects[first + 3].material.emissive = Color(0xff2010) * (b.braking ? 9.f : 1.5f);
        for (int i = 0; i < 4; i++) {
            float side = i & 1 ? 1.f : -1.f;
            bool front = i < 2;
            float angle = front ? b.steer * .38f : 0;
            Vec3 wf = f * std::cos(angle) + r * std::sin(angle), wr = cross(u, wf);
            Vec3 at = p + r * (side * .92f) + u * .38f + f * (front ? 1.38f : -1.35f);
            float c = std::cos(spin), s = std::sin(spin);
            poses[first + 4 + i] = poses[first + 8 + i] = pose(at, wr, u * c + wf * s, wf * c - u * s);
        }
    }
};
} // namespace slipline
