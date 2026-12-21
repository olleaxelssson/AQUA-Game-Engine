#pragma once
// The place itself: meshes, materials, lights and moving props for engine::Lighting.
#include "hero.h"
#include <random>
namespace ember {
inline Color linear(Color c) { return {std::pow(c.r, 2.2f), std::pow(c.g, 2.2f), std::pow(c.b, 2.2f)}; }
class Stage {
  public:
    Level level;
    std::vector<Matrix> poses;
    PostSettings post;

    void build(Lighting& gpu, Jobs& jobs, const World& w, const Hero& hero) {
        level.lights.clear();
        level.sun = {.78f, .36f, -.3f};
        level.sunlight = 5.2f;
        level.shadowDistance = 75; // More indoors, see update.
        level.zenith = 0x34578f, level.horizon = 0xf2b586, level.ground = 0x4a5a66;
        auto image = [&](const std::string& name, const Surface& s) {
            gpu.setImage("@ember/" + name, s.color);
            gpu.setImage("@ember/" + name + "-n", s.normal);
        };
        image("rock", rockSurface());
        image("plain", plainSurface());
        image("brick", blockSurface(4, 7, true));
        image("slab", blockSurface(3, 3, false));
        image("wood", woodSurface());
        cliffs(gpu, w);
        ruin(gpu, w);
        hall(gpu);
        props(gpu, w);
        for (auto& g : hero.garments) {
            Material m = paint(g.color, g.roughness, g.metallic);
            gpu.updateMesh("@ember/tove-" + g.name, g.skin.vertices);
            body.push_back(place("tove-" + g.name, m));
        }
        gpu.request(level, jobs);
    }
    void update(Lighting& gpu, const World& w, const Hero& hero, const Camera& cam, float time) {
        for (size_t i = 0; i < body.size(); i++) {
            // Vertices stay near zero for precision; the object carries the position.
            auto& g = hero.garments[i];
            gpu.updateMesh("@ember/tove-" + g.name, g.posed);
        }
        for (int i = 0; i < layout::planks; i++) {
            float t = std::max(0.f, w.planks[i].falling), spin = (i % 2 ? 1.f : -1.f) * t;
            Vec3 p = World::plank(i) + Vec3{std::sin(i * 2.1f) * t * .6f, -8.5f * t * t, 0};
            // Loose boards tremble just before they go.
            bool nervous = w.collapse >= 0 && w.planks[i].falling < 0;
            poses[plank + i] = pose(p + Vec3{0, nervous ? std::sin(time * 60 + i) * .012f : 0, 0}, Quat::euler({spin * 70, spin * 14, spin * 40 + std::sin(i * 5.3f) * 1.5f}));
            level.objects[plank + i].visible = t < 4;
        }
        for (int i = 0; i < 3; i++) {
            Quat q = Quat::axis({0, 1, 0}, w.mirrors[i].angle);
            poses[frame + i] = poses[glass + i] = pose(w.mirrors[i].position, q);
        }
        poses[door] = poses[emblem] = pose(w.doorCenter());
        float lit = w.sealLit ? 1.f : 0.f;
        glow = mix(glow, lit, .06f);
        level.objects[emblem].material.emissive = Color(0xffb045) * (glow * 5 + .02f);
        level.lights.clear();
        auto light = [&](Vec3 p, Color c, float power, float range) {
            if (level.lights.size() < 16)
                level.lights.push_back({Light::Type::Point, p, {0, -1, 0}, c, power, range});
        };
        for (int i = 0; i < 6; i++) {
            bool on = i + 1 < int(w.beam.size());
            level.objects[beam + i].visible = on;
            if (!on)
                continue;
            Vec3 a = w.beam[i], b = w.beam[i + 1], d = b - a;
            float width = 1 + .12f * std::sin(time * 9 + i);
            poses[beam + i] = pose((a + b) * .5f, Quat::between({0, 0, 1}, unit(d)), {width, width, length(d)});
            if (cam.eye.z > 45 && cam.eye.z < 100)
                light(b - unit(d) * .35f, 0xffb45e, 5, 7);
        }
        // Fires: seven pairs down the stair.
        bool inside = cam.eye.z > 90;
        for (int i = 0; i < 14; i++) {
            bool on = i / 2 < w.braziers;
            level.objects[flame + i].visible = on;
            if (!on)
                continue;
            float f = 1 + .16f * std::sin(time * 13 + i * 2.7f) + .1f * std::sin(time * 23 + i);
            poses[flame + i] = pose(brazier(i) + Vec3{0, 1.28f, 0}, Quat::axis({0, 1, 0}, time * 2 + i), {1 / f, f, 1 / f});
            if (inside && i % 2 == 0)
                light({0, brazier(i).y + 2.6f, brazier(i).z}, 0xff9440, 95 * f, 26);
        }
        if (inside) {
            light({1.2f, 7.35f, 104.2f}, 0xffa850, 3.2f, 7);
            light({0, 11, 97}, 0xffd0a0, 14, 14); // Daylight that comes in through the door.
        }
        level.objects[stranger].visible = level.objects[strangerLamp].visible = w.stranger;
        if (w.stranger) {
            float z = 146 + std::max(0.f, w.sceneTime - 25) * .5f;
            Vec3 p{.6f, stairHeight(z), z};
            poses[stranger] = pose(p, Quat::axis({0, 1, 0}, pi), {.42f, .42f, .42f});
            poses[strangerLamp] = pose(p + Vec3{-.45f, 1, -.3f}, {}, {.6f, .6f, .6f});
            light(p + Vec3{-.6f, 1.2f, -.8f}, 0xa8d8ff, 26, 16);
        }
        level.objects[journal].visible = !w.read;
        for (int i = 0; i < 14; i++) { // Gulls.
            int b = i / 2;
            float a = time * (.16f + b * .012f) + b * 1.3f, r = 13 + b * 3.5f, side = i % 2 ? 1.f : -1.f;
            Vec3 c{44 + std::cos(a) * r, 5 + b * 1.9f + std::sin(time * .4f + b) * 1.2f, 26 + std::sin(a) * r * 1.6f};
            Quat q = Quat::axis({0, 1, 0}, -a) * Quat::axis({0, 0, 1}, side * (.15f + .45f * std::sin(time * (5 + b * .4f) + b)));
            poses[gull + i] = pose(c, q, {side, 1, 1});
        }
        // Indoors the sky stops helping and the haze goes.
        float dark = ease((cam.eye.z - 88) / 9);
        level.ambient = mix(.62f, .055f, dark);
        level.shadowDistance = mix(75, 125, dark); // No sun may reach the end of the stair.
        level.objects[sea].visible = dark < .5f;
        post.bloom = mix(.07f, .13f, dark);
        post.exposure = mix(.92f, 1.25f, dark);
        post.threshold = 1.3f;
        post.fog = mix(.0052f, 0, dark);
        post.fogBase = -30;
        post.fogHeight = 42;
        post.fogSun = .3f;
    }

  private:
    std::vector<size_t> body;
    size_t plank = 0, frame = 0, glass = 0, door = 0, emblem = 0, beam = 0, flame = 0, stranger = 0, strangerLamp = 0, journal = 0, gull = 0, sea = 0;
    float glow = 0;
    static float stairHeight(float z) { return layout::top - std::max(0.f, std::floor((z - 110) / .6f) + 1) * .36f; }
    static Vec3 brazier(int i) {
        float z = 112.5f + (i / 2) * 7.f;
        return {i % 2 ? 5.6f : -5.6f, stairHeight(z), z};
    }
    static Material paint(Color c, float rough, float metal = 0, Color glow = 0x000000) {
        Material m;
        m.color = linear(c);
        m.roughness = rough, m.metallic = metal, m.emissive = glow;
        return m;
    }
    static Material textured(const std::string& name, Color c, float rough, float depth = 1) {
        Material m = paint(c, rough);
        m.texture = "@ember/" + name, m.normal = "@ember/" + name + "-n", m.normalScale = depth;
        return m;
    }
    size_t place(const std::string& mesh, const Material& m, bool cast = true, bool visible = true) {
        Object o;
        o.name = mesh, o.model = "@ember/" + mesh, o.material = m, o.cast = cast, o.visible = visible;
        level.objects.push_back(o);
        poses.push_back({});
        return poses.size() - 1;
    }
    size_t add(Lighting& gpu, const std::string& name, Vertices v, const Material& m, bool cast = true) {
        gpu.setMesh("@ember/" + name, std::move(v));
        return place(name, m, cast);
    }
    const Material stone = textured("rock", 0xb09a84, .92f, 1.3f), dark = textured("rock", 0x8a7a6e, .95f, 1.3f);
    const Material wall = textured("brick", 0xd2bd9c, .88f), floor = textured("slab", 0xc4b196, .85f), wood = textured("wood", 0xa98660, .8f), carved = textured("plain", 0xc9b89c, .85f);
    const Material bronze = paint(0xa87438, .34f, .95f);

    // A sheet of cliff. at(u, v) gives its base point; it is pushed along in by noise, never outwards.
    static Vertices sheet(int across, int up, const std::function<Vec3(float, float)>& at, Vec3 in, float depth, const std::function<bool(Vec3)>& skip = {}) {
        Vertices v;
        auto point = [&](int i, int j) {
            Vec3 p = at(float(i) / across, float(j) / up);
            float n = fbm(p * .085f, 5) * 1.5f - .3f, strata = std::abs(std::fmod(p.y * .22f + fbm(p * .06f, 3) * 2 + 100, 1.f) - .5f);
            return p + in * (std::max(0.f, n) * depth + strata * depth * .13f) + Vec3{0, (fbm(p * .2f + Vec3{9, 9, 9}, 3) - .45f) * 1.6f, 0};
        };
        for (int i = 0; i < across; i++)
            for (int j = 0; j < up; j++) {
                Vec3 a = point(i, j), c = point(i + 1, j + 1);
                if (skip && skip((a + c) * .5f))
                    continue;
                // The flat sheet tells which side is out. A folded piece may face any way.
                Vec3 b = point(i + 1, j), d = point(i, j + 1);
                auto base = [&](int x, int y) { return at(float(x) / across, float(y) / up); };
                float side = dot(cross(base(i + 1, j + 1) - base(i, j), base(i, j + 1) - base(i + 1, j)), in) < 0 ? -1.f : 1.f;
                quad(v, a, b, c, d, (a + c) * .5f + unit(cross(c - a, d - b)) * side * 9, 6.5f);
            }
        smooth(v, .2f);
        return v;
    }
    void cliffs(Lighting& gpu, const World& w) {
        // Platforms: the walkable tops continue as rock down into the sea.
        for (auto& b : w.blocks) {
            if (b.stuff != Stuff::Rock && b.name != "court")
                continue;
            float top = b.center.y + b.size.y / 2, bottom = -32;
            if (b.name == "court")
                top -= .3f;
            float rough = b.name == "cliff" ? .2f : b.name == "court" ? .5f : .3f;
            Vertices v;
            rock(v, {b.center.x, (top + bottom) / 2, b.center.z}, {b.size.x, top - bottom, b.size.z}, rough, .62f, 4, b.name == "court" ? 5.f : -1.f);
            add(gpu, "mass-" + b.name, std::move(v), stone);
        }
        add(gpu, "cliff-west", sheet(64, 52, [](float u, float v) { return Vec3{-4.35f - 7 * std::max(0.f, v - .5f), -33 + v * 72, mix(-34.f, 65.f, u)}; }, {-1, 0, 0}, 8), dark);
        add(gpu, "cliff-court", sheet(26, 44, [](float u, float v) { return Vec3{-12.9f - 6 * std::max(0.f, v - .6f), 5 + v * 40, mix(63.f, 97.f, u)}; }, {-1, 0, 0}, 5), dark);
        add(gpu, "cliff-shoulder", sheet(10, 52, [](float u, float v) { return Vec3{mix(-14.f, -4.f, u), -33 + v * 72 * .55f, 64.2f}; }, {0, 0, 1}, .3f, [](Vec3 p) { return p.y > 6.6f; }), dark);
        add(gpu, "cliff-north", sheet(90, 56, [](float u, float v) {
            float x = mix(-50.f, 74.f, u); // A headland that turns away from the sea.
            return Vec3{x, -33 + v * (72 - std::max(0.f, x - 20) * .7f), 95.2f + 10 * std::max(0.f, v - .75f) + std::pow(std::max(0.f, x - 13), 1.35f)}; }, {0, 0, 1}, 15,
                                      [](Vec3 p) { return std::abs(p.x) < 12.6f && p.y > 5 && p.y < 21.5f; }), dark);
        // Stacks in the sea.
        Vertices far;
        std::mt19937 random(5);
        auto r = [&] { return random() / 4294967296.f; };
        for (int i = 0; i < 26; i++) {
            float x = 30 + r() * 190, z = -150 + r() * 300, s = 5 + r() * 15, h = s * (1.2f + r() * 2);
            if (x < 62 && z > -40 && z < 20)
                continue;
            boulder(far, {x, -34 + h * .55f, z}, {s, h * 1.2f, s * (.7f + r() * .6f)}, 7, 22);
        }
        add(gpu, "stacks", std::move(far), dark, false);
        Vertices small; // Boulders at the landing, and rubble in the court.
        for (Vec3 p : {Vec3{-3.4f, .35f, -5.6f}, {-1.9f, .2f, -6}, {3.7f, .25f, -5.7f}, {4, .2f, 9}, {-3.8f, .5f, 10.5f}, {3.8f, .2f, 19}, {-3.9f, .3f, 24.4f}, {-3.7f, 7.3f, 30}, {3.9f, 7.2f, 36.6f},
                       {-10.6f, 7.4f, 68}, {10.8f, 7.3f, 76}, {-10.9f, 7.3f, 80}, {-6.5f, 7.2f, 89.6f}, {9.7f, 7.2f, 89}})
            boulder(small, p, {1.2f + r() * .8f, 1 + r() * .6f, 1.1f + r() * .8f}, 2);
        add(gpu, "boulders", std::move(small), stone);
        // Water, with waves in the normals that fade out towards the horizon.
        Vertices water;
        constexpr int cells = 130;
        auto wave = [&](int i, int j) {
            float u = 2.f * i / cells - 1, v = 2.f * j / cells - 1;
            float x = 60 + u * 330, z = 30 + v * 330, fade = .11f * std::max(0.f, 1 - std::max(std::abs(u), std::abs(v)) * 1.03f);
            float nx = fbm({x * .13f, z * .13f, 3}, 3) - fbm({x * .13f + .35f, z * .13f, 3}, 3), nz = fbm({x * .13f, z * .13f, 3}, 3) - fbm({x * .13f, z * .13f + .35f, 3}, 3);
            return LitVertex{{x, -30, z}, unit(Vec3{nx * fade * 14, 1, nz * fade * 14})};
        };
        for (int i = 0; i < cells; i++)
            for (int j = 0; j < cells; j++)
                for (auto [a, b] : {std::pair{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}})
                    water.push_back(wave(i + a, j + b));
        for (auto [x, z] : {std::pair{-1.f, -1.f}, {1.f, -1.f}, {1.f, 1.f}, {-1.f, -1.f}, {1.f, 1.f}, {-1.f, 1.f}})
            water.push_back({{x * 6000, -30.5f, z * 6000}, {0, 1, 0}});
        sea = add(gpu, "sea", std::move(water), paint(0x24485a, .13f), false);
        // Grass: thin bent blades in tufts.
        Vertices grass;
        auto tuft = [&](Vec3 c, int blades, float height) {
            for (int i = 0; i < blades; i++) {
                float a = r() * 6.28f, h = height * (.5f + r() * .7f);
                Vec3 out{std::cos(a), 0, std::sin(a)}, side{-out.z * .014f, 0, out.x * .014f}, b = c + out * (r() * .16f);
                Vec3 m = b + out * (h * .18f) + Vec3{0, h * .6f, 0}, t = b + out * (h * .55f) + Vec3{0, h, 0};
                Vec3 n = unit(Vec3{out.x * .4f, 1, out.z * .4f});
                for (Vec3 p : {b - side, b + side, m + side * .7f, b - side, m + side * .7f, m - side * .7f, m - side * .7f, m + side * .7f, t})
                    grass.push_back({p, n});
            }
        };
        struct Patch {
            float x0, x1, z0, z1, y;
            int count;
        };
        for (auto p : {Patch{-4.2f, 4.2f, -5.8f, 13.6f, 0, 190}, {-4.2f, 4.2f, 17, 25.6f, 0, 90}, {-4.2f, 4.2f, 26.6f, 39.4f, 7, 150}, {-11.5f, 11.5f, 66, 91, 7, 150}})
            for (int i = 0; i < p.count; i++) {
                Vec3 c{mix(p.x0, p.x1, r()), p.y - .03f, mix(p.z0, p.z1, r())};
                bool path = std::abs(c.x - std::sin(c.z * .3f) * .8f) < 1.1f; // Kept worn where people walk.
                if (!path && fbm(c * .5f, 3) > .4f)
                    tuft(c, 16, .3f);
            }
        add(gpu, "grass", std::move(grass), paint(0x8a8f4a, .9f), false);
    }
    void column(Vertices& v, Vec3 base, float height, bool broken) {
        box(v, base + Vec3{0, .2f, 0}, {1.3f, .4f, 1.3f});
        lathe(v, base, {{.56f, .4f}, {.5f, .55f}, {.46f, height * .5f}, {.42f, height}, {0, height + (broken ? .25f : 0)}}, 16);
        if (!broken) {
            lathe(v, base, {{.42f, height - .3f}, {.62f, height}, {.62f, height + .1f}, {0, height + .1f}}, 16);
            box(v, base + Vec3{0, height + .25f, 0}, {1.35f, .35f, 1.35f});
        }
    }
    // A robed keeper with a lamp held out. Also the shape far down the stair.
    static Vertices keeper() {
        auto f = [](Vec3 p) {
            float robe = capsule({p.x, p.y, p.z * 1.25f}, {0, .3f, 0}, {0, 2.9f, 0}, .78f, .42f);
            float folds = std::sin(std::atan2(p.z, p.x) * 11 + std::sin(p.y * 1.3f)) * .035f * std::clamp(2.6f - p.y, 0.f, 1.5f);
            float shoulders = capsule(p, {-.42f, 3, 0}, {.42f, 3, 0}, .26f, .26f), hood = capsule(p, {0, 3.45f, .02f}, {0, 3.75f, -.06f}, .34f, .25f);
            float arms = std::min(capsule(p, {-.55f, 2.95f, .05f}, {-.3f, 2.35f, .62f}, .19f, .15f), capsule(p, {.55f, 2.95f, .05f}, {.3f, 2.35f, .62f}, .19f, .15f));
            float d = blendMin(blendMin(blendMin(robe - folds, shoulders, .3f), hood, .16f), arms, .2f);
            return std::max(d, -capsule(p, {0, 3.52f, .36f}, {0, 3.62f, .3f}, .2f, .17f)); // The face is a hollow.
        };
        auto v = surface(f, {-1.1f, 0, -1}, {1.1f, 4.2f, 1.2f}, .06f);
        for (auto& a : v)
            a = vertex(a.pos, a.normal, 2.4f);
        return v;
    }
    void ruin(Lighting& gpu, const World& w) {
        Vertices brick, slab, shafts;
        for (auto& b : w.blocks) {
            if (b.name.starts_with("hall") || b.name.starts_with("front") || b.name == "lintel")
                continue;
            if (b.stuff == Stuff::Brick)
                box(brick, b.center, b.size, 3.4f);
        }
        // The walls have lost courses: stepped remains on top.
        std::mt19937 random(11);
        auto r = [&] { return random() / 4294967296.f; };
        for (int i = 0; i < 18; i++) {
            float z = 65.5f + i * 1.4f;
            box(brick, {12.4f, 8.3f + r() * .5f, z}, {1.14f, r() * 1.8f, 1.38f}, 3.4f);
            box(brick, {-12.4f, 15 + r() * .4f, z}, {1.14f, r() * 1.7f, 1.38f}, 3.4f);
            float x = i < 9 ? -12 + i * 1.1f : 3.2f + (i - 9) * 1.1f;
            box(brick, {x, i < 9 ? 11.4f : 10, 64.6f}, {1.08f, r() * 1.6f, 1.14f}, 3.4f);
        }
        for (float s : {-1.f, 1.f}) // Gate posts.
            box(brick, {s * 2.2f, 9.6f, 64.6f}, {.9f, 5.2f, 1.5f}, 3.4f);
        // The front of the hall: walls, a stepped frame around the door, a band and buttresses.
        for (float s : {-1.f, 1.f}) {
            box(brick, {s * 7.5f, 14, 93}, {11, 14, 2}, 3.4f);
            box(brick, {s * 2.6f, 10.6f, 91.8f}, {.8f, 7.2f, .7f}, 3.4f);
            box(brick, {s * 3.5f, 11, 91.95f}, {1, 8, .5f}, 3.4f);
            for (float x : {6.6f, 11.6f})
                box(brick, {s * x, 13, 91.6f}, {1.1f, 12, 1}, 3.4f);
        }
        box(brick, {0, 17, 93}, {4, 8, 2}, 3.4f);
        box(brick, {0, 14.4f, 91.8f}, {7.8f, .9f, .9f}, 3.4f);
        box(brick, {0, 19.6f, 91.7f}, {26, .7f, 1.1f}, 3.4f);
        box(brick, {0, 21.2f, 93}, {26.6f, .5f, 2.8f}, 3.4f);
        add(gpu, "walls", std::move(brick), wall);
        box(slab, {0, 6.85f, 80}, {26, .3f, 32}, 3.2f);
        for (int i = 0; i < 3; i++)
            box(slab, {0, 7.02f + i * .0f, 90.9f + i * .3f}, {6 - i * .6f, .06f + i * .05f, 1.4f}, 3.2f);
        add(gpu, "paving", std::move(slab), floor);
        for (auto [x, z, h, broken] : {std::tuple{-5.f, 76.f, 5.2f, false}, {-5.f, 80.5f, 3.1f, true}, {3.4f, 76.f, 1.5f, true}, {3.4f, 80.5f, 5.2f, false}, {-9.f, 86.f, 4.f, true}, {9.8f, 81.f, 2.2f, true}})
            column(shafts, {x, 7, z}, h, broken);
        // A fallen one.
        Vertices fallen;
        lathe(fallen, {}, {{0, 0}, {.42f, 0}, {.45f, 3.4f}, {0, 3.4f}}, 16);
        for (auto& v : fallen) {
            Quat q = Quat::euler({90, 34, 0});
            v.pos = Vec3{-9.6f, 7.42f, 74} + q.rotate(v.pos);
            v.normal = q.rotate(v.normal);
        }
        shafts.insert(shafts.end(), fallen.begin(), fallen.end());
        add(gpu, "columns", std::move(shafts), carved);
        auto figure = keeper();
        gpu.setMesh("@ember/keeper", figure);
        for (float s : {-1.f, 1.f}) {
            size_t i = place("keeper", carved);
            poses[i] = pose({s * 5, 7.6f, 90.1f}, Quat::axis({0, 1, 0}, pi - s * .15f), {1.12f, 1.12f, 1.12f});
        }
        Vertices bases, lamps, fires;
        for (float s : {-1.f, 1.f}) {
            box(bases, {s * 5, 7.3f, 90}, {2.2f, .6f, 2}, 2);
            Vec3 c{s * 5, 10.2f, 89.25f};
            lathe(lamps, c, {{0, 0}, {.17f, 0}, {.17f, .05f}, {.12f, .07f}}, 10);
            lathe(lamps, c, {{.14f, .42f}, {.17f, .44f}, {0, .6f}}, 10);
            lathe(fires, c, {{.11f, .06f}, {.12f, .25f}, {.1f, .43f}}, 10);
        }
        add(gpu, "bases", std::move(bases), wall);
        add(gpu, "keeper lamps", std::move(lamps), bronze);
        add(gpu, "keeper glass", std::move(fires), paint(0xd8c9a8, .1f));
        // The tower above, with the light that should not burn.
        Vertices tower, room, burning;
        lathe(tower, {0, 20, 106}, {{5.2f, 0}, {4.2f, 9}, {3.6f, 20}, {4.4f, 21}, {4.4f, 22}, {3, 22}}, 24, 3.4f);
        for (int i = 0; i < 8; i++) {
            float a = i * pi / 4;
            box(room, {std::cos(a) * 2.7f, 44, 106 + std::sin(a) * 2.7f}, {.3f, 4.2f, .3f});
        }
        lathe(room, {0, 46, 106}, {{3.4f, 0}, {3.4f, .3f}, {1.6f, 1.7f}, {0, 3}}, 16);
        lathe(burning, {0, 42, 106}, {{0, .3f}, {1, .8f}, {1.25f, 1.8f}, {.8f, 3}, {0, 3.7f}}, 14);
        add(gpu, "tower", std::move(tower), wall);
        add(gpu, "tower room", std::move(room), bronze);
        add(gpu, "tower light", std::move(burning), paint(0x331800, .5f, 0, Color(0xffb050) * 16), false);
        // Door with a sun and its rays.
        Vertices leaf, sign;
        box(leaf, {0, 0, 0}, {4, 6, .6f}, 2);
        for (float s : {-1.f, 1.f})
            box(leaf, {s * 1.75f, 0, -.32f}, {.22f, 6, .12f}, 2);
        door = add(gpu, "door", std::move(leaf), textured("brick", 0x8d8577, .7f, .6f));
        Vec3 c{0, layout::beamHeight - 10, -.36f};
        for (int i = 0; i < 28; i++) {
            float a = i * 2 * pi / 28;
            Quat q = Quat::axis({0, 0, 1}, a);
            box(sign, c + q.rotate({0, .62f, 0}), {.15f, .06f, .06f}, 1, q);
            if (i % 2 == 0)
                box(sign, c + q.rotate({0, 1 + (i % 4 ? 0 : .15f), 0}), {.05f, i % 4 ? .4f : .7f, .06f}, 1, q);
        }
        emblem = add(gpu, "emblem", std::move(sign), paint(0x8a5c28, .35f, .9f), false);
        // Ledges cut into the wall.
        Vertices holds; // Pale, so that they read as a way up.
        for (auto& l : w.ledges)
            if (l.a.z > 20 && l.a.z < 30) {
                Vec3 m = (l.a + l.b) * .5f;
                box(holds, {m.x, m.y - .1f, m.z + .3f}, {length(l.b - l.a) + .16f, .2f, .62f}, 2);
                box(holds, {m.x, m.y - .25f, m.z + .38f}, {length(l.b - l.a) - .2f, .14f, .56f}, 2);
            }
        add(gpu, "holds", std::move(holds), textured("plain", 0xf6e6c6, .85f));
    }
    void hall(Lighting& gpu) {
        Vertices brick, slab, posts;
        for (float s : {-1.f, 1.f}) {
            box(brick, {s * 9.5f, 14, 103}, {1, 16, 18}, 3.4f);
            for (float z : {98.f, 103.f, 108.f})
                column(posts, {s * 6.6f, 7, z}, 13, false);
            box(brick, {s * 15, -6, 146}, {1, 70, 73}, 3.4f);
            box(brick, {s * 12, 14, 110.6f}, {6, 16, 1.2f}, 3.4f);
            for (int i = 0; i < 6; i++)
                column(posts, {s * 8.6f, -32, 115 + i * 11.f}, 50, false);
        }
        box(brick, {0, 22.3f, 139}, {32, 1, 88}, 3.4f);
        box(brick, {0, -6, 183}, {32, 70, 1}, 3.4f);
        add(gpu, "hall walls", std::move(brick), wall);
        box(slab, {0, 6.9f, 103}, {18, .2f, 14}, 3.2f);
        box(slab, {0, -12, 109.9f}, {30, 37.8f, .4f}, 3.2f);
        for (int i = 0; i < 108; i++) {
            float z = 110.3f + i * .6f;
            box(slab, {0, stairHeight(z) - .4f, z}, {29, .8f, .6f}, 3.2f); // Wall to wall.
        }
        add(gpu, "stair", std::move(slab), floor);
        add(gpu, "hall columns", std::move(posts), carved);
        Vertices bowls, fire;
        for (int i = 0; i < 14; i++)
            lathe(bowls, brazier(i), {{.3f, 0}, {.12f, .1f}, {.1f, .8f}, {.5f, 1.1f}, {.52f, 1.2f}, {.4f, 1.15f}, {0, 1.05f}}, 14);
        add(gpu, "bowls", std::move(bowls), bronze);
        lathe(fire, {}, {{0, -.15f}, {.3f, 0}, {.24f, .3f}, {.1f, .62f}, {0, .95f}}, 7);
        gpu.setMesh("@ember/flame", fire);
        flame = poses.size();
        for (int i = 0; i < 14; i++)
            place("flame", paint(0x331000, .8f, 0, Color(0xff7418) * 6), false, false);
        // Aksel's lantern.
        Vertices lantern, small;
        Vec3 at{1.2f, 7, 103.8f};
        lathe(lantern, at, {{0, .01f}, {.1f, .01f}, {.1f, .05f}, {.07f, .06f}}, 12);
        lathe(lantern, at, {{.075f, .23f}, {.1f, .24f}, {.05f, .31f}, {0, .33f}}, 12);
        for (int i = 0; i < 4; i++)
            box(lantern, at + Vec3{std::cos(i * pi / 2) * .078f, .145f, std::sin(i * pi / 2) * .078f}, {.012f, .19f, .012f});
        lathe(small, at, {{0, .06f}, {.03f, .08f}, {.024f, .14f}, {0, .21f}}, 9);
        add(gpu, "lantern", std::move(lantern), bronze);
        add(gpu, "lantern fire", std::move(small), paint(0x331000, .8f, 0, Color(0xffa040) * 9), false);
        stranger = place("keeper", paint(0x16181d, .9f), true, false);
        strangerLamp = place("flame", paint(0x001018, .8f, 0, Color(0x9cd4ff) * 6), false, false);
    }
    void props(Lighting& gpu, const World& w) {
        Vertices board, rope, stand, ring, disc, lens, ray, wing, pack, page;
        for (int k = 0; k < 4; k++)
            box(board, {0, 0, -.74f + k * .49f}, {2.4f + (k % 2 ? .12f : -.05f), .1f, .45f}, 1.6f);
        for (float s : {-1.f, 1.f})
            box(board, {s * .8f, -.1f, 0}, {.14f, .14f, 2}, 1.6f);
        gpu.setMesh("@ember/plank", board);
        plank = poses.size();
        for (int i = 0; i < layout::planks; i++)
            place("plank", wood);
        // Ropes sag between posts at both ends.
        Vertices posts;
        for (float s : {-1.f, 1.f}) {
            for (float z : {39.7f, 64.f})
                box(posts, {s * 1.45f, 7.6f, z}, {.22f, 1.7f, .22f}, 1.6f);
            for (int k = 0; k < 24; k++) {
                auto at = [&](int i) { return Vec3{s * 1.42f, 8.25f - 1.1f * std::sin(i * pi / 24), mix(39.7f, 64.f, i / 24.f)}; };
                Vec3 a = at(k), b = at(k + 1);
                box(rope, (a + b) * .5f, {.045f, .045f, length(b - a) + .02f}, 1, Quat::between({0, 0, 1}, unit(b - a)));
            }
        }
        add(gpu, "posts", std::move(posts), wood);
        add(gpu, "rope", std::move(rope), paint(0x8f7a55, .95f));
        for (auto& m : w.mirrors) {
            box(stand, {m.position.x, 7.08f, m.position.z}, {1.15f, .16f, 1.15f}, 2);
            box(stand, {m.position.x, 7.45f, m.position.z}, {.8f, .7f, .8f}, 2);
            box(stand, {m.position.x, 7.85f, m.position.z}, {.95f, .14f, .95f}, 2);
        }
        box(stand, {-9.4f, 7.45f, 72}, {1.2f, .9f, 1.2f}, 2);
        add(gpu, "stands", std::move(stand), wall);
        auto circle = [](Vertices& v, float inner, float outer, float z0, float z1, Quat q, Vec3 c) {
            Vertices part;
            lathe(part, {}, {{inner, z0}, {outer, z0}, {outer, z1}, {inner, z1}, {inner, z0}}, 28);
            Quat t = q * Quat::axis({1, 0, 0}, pi / 2);
            for (auto& a : part)
                a.pos = c + t.rotate(a.pos), a.normal = t.rotate(a.normal), v.push_back(a);
        };
        circle(ring, .42f, .52f, -.05f, .05f, {}, {});
        circle(ring, 0, .43f, -.05f, -.02f, {}, {});
        for (float s : {-1.f, 1.f})
            box(ring, {s * .57f, -.12f, 0}, {.07f, .95f, .1f});
        box(ring, {0, -.56f, 0}, {1.2f, .08f, .14f});
        circle(disc, 0, .425f, .0f, .015f, {}, {});
        gpu.setMesh("@ember/mirror frame", ring);
        gpu.setMesh("@ember/mirror glass", disc);
        frame = poses.size();
        for (int i = 0; i < 3; i++)
            place("mirror frame", bronze);
        glass = poses.size();
        for (int i = 0; i < 3; i++)
            place("mirror glass", paint(0xf4f0e6, .04f, 1));
        Vertices holder;
        Quat east = Quat::axis({0, 1, 0}, pi / 2);
        circle(holder, .5f, .64f, -.09f, .09f, east, layout::emitter);
        box(holder, layout::emitter - Vec3{0, .66f, 0}, {.3f, .3f, .3f});
        circle(lens, 0, .5f, -.03f, .03f, east, layout::emitter);
        add(gpu, "lens holder", std::move(holder), bronze);
        add(gpu, "lens", std::move(lens), paint(0x553311, .05f, 0, Color(0xffc070) * 5), false);
        box(ray, {}, {.035f, .035f, 1});
        gpu.setMesh("@ember/ray", ray);
        beam = poses.size();
        for (int i = 0; i < 6; i++)
            place("ray", paint(0x331800, 1, 0, Color(0xffc478) * 7), false);
        for (int i = 0; i < 2; i++) // Gull wings: two flat triangles each.
            for (Vec3 p : {Vec3{0, 0, -.14f}, {.62f, .06f, .02f}, {0, 0, .14f}, {.62f, .06f, .02f}, {1.15f, -.04f, -.12f}, {.3f, .03f, .08f}})
                if (!i)
                    wing.push_back({p, {0, 1, 0}});
        gpu.setMesh("@ember/wing", wing);
        gull = poses.size();
        for (int i = 0; i < 14; i++)
            place("wing", paint(0xe9e6df, .9f), false);
        Vec3 j = layout::journal;
        rock(pack, j + Vec3{.35f, .22f, .25f}, {.42f, .5f, .3f}, .07f, .07f, 1);
        lathe(pack, j + Vec3{.35f, .5f, .25f}, {{0, 0}, {.12f, .01f}, {.13f, .1f}, {0, .16f}}, 10);
        add(gpu, "pack", std::move(pack), paint(0x4d5b46, .9f));
        for (float s : {-1.f, 1.f})
            box(page, j + Vec3{s * .085f, .035f, 0}, {.165f, .014f, .23f}, 1, Quat::axis({0, 0, 1}, s * .12f));
        journal = add(gpu, "journal", std::move(page), paint(0xefe3c4, .9f));
    }
};
} // namespace ember
