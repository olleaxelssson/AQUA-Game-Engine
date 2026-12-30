// A forest on a hill, drawn in full, with levels of detail, and with impostors. Checks that the pictures agree and that
// the work drops, and prints the times. DetailTests <d3d11|vk|gl> <Runtime folder> [folder for pictures] [Forest.level]
#include "window.hpp"
#include <engine/animation.hpp>
#include <engine/cover.hpp>
constexpr uint16_t W = 1280, H = 720;
constexpr auto now = std::chrono::steady_clock::now;
double since(std::chrono::steady_clock::time_point begin) { return std::chrono::duration<double, std::milli>(now() - begin).count(); }
using Show = DetailStep::Show;
using View = Lighting::View;
// A closed surface around the y axis: rings of points from bottom to top.
void lathe(std::vector<LitVertex>& out, int around, int rings, float v0, float v1, auto at) {
    for (int k = 0; k < rings; k++)
        for (int i = 0; i < around; i++) {
            auto point = [&](int a, int b) {
                float u = float(a) / around, t = float(b) / rings;
                auto p = at(u * 2 * pi, t), n = cross(at(u * 2 * pi, t + .01f) - p, at(u * 2 * pi + .01f, t) - p);
                const float l = std::max(1e-9f, length(n));
                return LitVertex{p, {n.x / l, n.y / l, n.z / l}, u * 3, v0 + (v1 - v0) * t, {1, 0, 0, 1}};
            };
            auto a = point(i, k), b = point(i + 1, k), c = point(i + 1, k + 1), d = point(i, k + 1);
            out.insert(out.end(), {a, c, b, a, d, c});
        }
}
std::vector<LitVertex> tree() {
    std::vector<LitVertex> v;
    lathe(v, 16, 8, 0, .24f, [](float a, float t) { float r = .28f - .16f * t; return Vec3{r * std::cos(a), 2.4f * t, r * std::sin(a)}; });
    for (int k = 0; k < 4; k++) { // Skirts of branches.
        float low = 1.5f + k * 1.15f, wide = 1.9f - k * .38f;
        lathe(v, 48, 16, .27f, 1, [=](float a, float t) {
            float r = (wide * (1 - t) + .02f) * (1 + .16f * std::sin(a * 9 + k) * (1 - t) + .05f * std::sin(a * 23 + t * 19));
            return Vec3{r * std::cos(a), low + 1.9f * t - .3f * (1 - t) * std::abs(std::sin(a * 4.5f)), r * std::sin(a)};
        });
    }
    return v;
}
std::vector<LitVertex> rock() {
    std::vector<LitVertex> v;
    lathe(v, 64, 40, 0, 1, [](float a, float t) {
        float b = t * pi, r = 1 + .13f * std::sin(a * 3 + 2 * b) * std::sin(b) + .07f * std::sin(a * 7 + b * 5) * std::sin(b);
        return Vec3{1.3f * r * std::sin(b) * std::cos(a), -.7f * r * std::cos(b), r * std::sin(b) * std::sin(a)};
    });
    return v;
}
// Gives light the meshes and pictures of the forest. It lets them go when it prepares a level without them.
void setModels(Lighting& light) {
    const auto begin = now();
    light.setMesh("@tree", tree(), true);
    light.setMesh("@rock", rock(), true);
    print("levels made in", since(begin), "ms");
    for (auto key : {"@tree", "@rock"}) {
        auto info = light.mesh(key);
        CHECK(info && info->levels.size() >= 3 && info->levels[0].triangles == info->triangles);
    }
    light.setImage("@bark", paint([](int x, int y) {
        float n = .8f + .2f * std::sin(x * 1.1f + y * .4f);
        return y < 16 ? std::array{.42f * n, .29f * n, .2f * n, 1.f} : std::array{.23f * n, .42f * n + .05f * ((x * 7 + y * 3) % 5), .2f * n, 1.f};
    }));
    light.setImage("@stone", paint([](int x, int y) { float n = .5f + .1f * std::sin(x * .5f) * std::cos(y * .9f); return std::array{n, n, n * .95f, 1.f}; }));
}
Level syntheticForest() {
    Level forest;
    forest.lights.clear();
    Object field;
    field.model = "@terrain", field.material.roughness = 1, field.material.metallic = 0;
    Terrain t(128, 512);
    t.apply({.x = 30, .z = 150, .radius = 130, .amount = 28});
    t.apply({.x = -120, .z = 60, .radius = 80, .amount = 14});
    field.terrain = std::make_shared<Terrain>(t);
    forest.objects = {field};
    uint32_t seed = 7;
    auto random = [&] { return float((seed = seed * 1664525 + 1013904223) >> 8) / float(1 << 24); };
    for (int i = 0; i < 1000; i++) {
        Object o;
        const bool stone = i % 6 == 5;
        float x = random() * 400 - 200, z = random() * 440 - 200, s = .7f + random() * .9f;
        if (std::abs(x) < 9 && z < -120)
            x += 24; // Open ground before the camera.
        auto y = t.raycast({x, 200, z}, {0, -1, 0});
        CHECK(y);
        o.model = stone ? "@rock" : "@tree";
        o.transform.position = {x, 200 - *y, z};
        o.transform.rotation = {stone ? random() * .6f : 0, random() * 6.28f, 0};
        o.transform.scale = {s, s * (.8f + random() * .5f), stone ? s * 1.5f : s}; // Uneven on purpose.
        o.material.texture = stone ? "@stone" : "@bark";
        float shade = .6f + random() * .4f;
        o.material.color = {shade, .9f, shade * .9f};
        o.material.metallic = 0, o.material.roughness = .85f;
        o.impostor = true;
        forest.objects.push_back(o);
    }
    return forest;
}
Stats draw(Lighting& light, const Level& level, const Camera& cam, const Target& target) {
    auto stats = light.render(level, level.matrices(), cam, target.width, target.height, {}, 0, target.buffer.idx);
    bgfx::frame();
    return stats;
}
// Detail groups: big and small objects at two fields of view, a step for each kind, soft changes, plants, and off at detail 0.
void groups(Lighting& light, Jobs& jobs, Level woods) {
    Target target(320, 240);
    Level l;
    l.shadows = false;
    for (float scale : {1.f, 10.f}) { // Ten times as large at ten times the distance looks the same.
        auto& o = l.objects.emplace_back(thing("Rock", {scale > 1 ? 12.f : -1.2f, 0, 0}, {scale, scale, scale}));
        o.model = "@rock", o.material.texture = "@stone";
        o.details = {{Show::Mesh, .5f, 2}, {Show::Mesh, .2f, 0, "@box"}, {Show::Impostor, .1f}, {Show::Nothing, .02f}};
    }
    setModels(light);
    light.prepare(l, jobs);
    light.detail(1);
    Camera cam;
    cam.farPlane = 20000;
    auto look = [&](size_t object, float size, float fov = 60) { // Puts the camera where the object fills this part of the height.
        cam.fov = fov, cam.target = cam.eye = l.objects[object].transform.position;
        cam.eye.z -= 100; // To learn the size.
        draw(light, l, cam, target);
        cam.eye.z = cam.target.z - 100 * light.detailOf(object).size / size;
        draw(light, l, cam, target);
        auto stats = draw(light, l, cam, target); // The second one has the impostor.
        CHECK(std::abs(light.detailOf(object).size - size) < size * .08f); // Its middle is not quite at its origin.
        return stats;
    };
    const auto levels = light.mesh("@rock")->levels;
    for (float fov : {25.f, 60.f, 100.f})
        for (size_t object : {0, 1}) {
            l.objects[1 - object].visible = false;
            for (auto [size, step] : {std::pair{.8f, 0}, {.3f, 1}, {.15f, 2}, {.05f, 3}, {.01f, 4}}) {
                auto stats = look(object, size, fov);
                CHECK(light.detailOf(object).step == step);
                CHECK(step < 2 ? stats.triangles > 12 && stats.triangles <= levels[step ? 2 : 0].triangles : stats.triangles == (step == 2 ? 12 : step == 3 ? 2 : 0));
                CHECK(stats.impostors == (step == 3));
            }
            l.objects[1 - object].visible = true;
        }
    // Near a limit both steps are drawn, as one object.
    l.objects[1].visible = false;
    auto both = look(0, .2f), last = look(0, .1f), leaving = look(0, .02f);
    CHECK(both.triangles == levels[2].triangles + 12 && both.objects == 1 && !both.impostors);
    CHECK(last.triangles == 12 + 2 && last.objects == 1 && last.impostors == 1);
    CHECK(leaving.triangles == 2 && leaving.objects == 1);
    look(0, .3f);
    auto place = [&](float size) { // Without the look from far away, which would be a jump.
        cam.eye.z = cam.target.z - (cam.target.z - cam.eye.z) * light.detailOf(0).size / size;
        draw(light, l, cam, target);
        return light.detailOf(0).step;
    };
    CHECK(place(.21f) == 1 && place(.19f) == 2 && place(.17f) == 2 && place(.21f) == 1);
    // The preview of the editor, and full detail.
    light.forceDetail(std::pair{size_t(0), 2});
    CHECK(place(.6f) == 2);
    light.forceDetail({});
    CHECK(place(.6f) == 0);
    light.detail(0);
    look(0, .01f);
    CHECK(draw(light, l, cam, target).triangles == levels[0].triangles);
    light.detail(1);
    // Plants follow the group of the object that they copy.
    setModels(light);
    woods.objects.resize(2);
    woods.objects[1].visible = false, woods.objects[1].detailBand = 0; // To count each tree in one step.
    Terrain t(128, 512);
    t.kinds = {{1, 6, 1, 1, 2, 2000}};
    t.plant(0, 0, 0, 200, 1, 5);
    woods.objects[0].terrain = std::make_shared<Terrain>(t);
    cam = {.eye = {0, 30, -300}, .farPlane = 2000};
    auto trees = [&](std::vector<DetailStep> steps) {
        woods.objects[1].details = std::move(steps);
        light.plantsOnCard(SIZE_MAX), light.prepare(woods, jobs);
        draw(light, woods, cam, target), draw(light, woods, cam, target);
        return draw(light, woods, cam, target);
    };
    auto all = trees({}), gone = trees({{Show::Nothing, .5f}}), flat = trees({{Show::Impostor, .5f}});
    CHECK(gone.objects + 100 < all.objects && flat.objects == all.objects && flat.impostors + gone.objects == all.objects);
}
// Another scene, or a resized terrain, at the same place in the object list must draw its own plants.
void terrainChange(Lighting& light, Jobs& jobs, Level l) {
    Target target(320, 240);
    const Camera cam{.eye = {0, 90, -120}, .farPlane = 900};
    setModels(light);
    l.objects.resize(2);
    l.objects[1].impostor = l.objects[1].visible = false;
    auto drawn = [&](int cells, float size, bool plants) {
        Terrain t(cells, size);
        t.kinds = {{1, 6, .8f, 1.2f, 2, 2000}};
        if (plants)
            t.plant(0, 0, 0, size / 2, 2, 5);
        l.objects[0].terrain = std::make_shared<Terrain>(t);
        light.prepare(l, jobs);
        return draw(light, l, cam, target).objects;
    };
    CHECK(drawn(128, 128, true) > drawn(128, 128, false) + 50);
    CHECK(drawn(64, 100, true) > drawn(64, 100, false) + 50);  // Other cells and size.
    CHECK(drawn(64, 128, true) > drawn(64, 128, false) + 50);  // Other size.
    CHECK(drawn(128, 128, true) > drawn(64, 100, false) + 50); // Other cells again.
    CHECK(drawn(64, 100, true) > 50);
}
struct Shot {
    Picture pixels;
    Stats stats;
};
double differ(const Shot& a, const Shot& b) { // Mean difference of a channel, 0 to 255.
    double sum = 0;
    for (size_t i = 0; i < a.pixels.size(); i++)
        if (i % 4 != 3)
            sum += std::abs(a.pixels[i] - b.pixels[i]);
    return sum / (double(W) * H * 3);
}
// PostSettings::lively and Material::thin: ground that grows by rules, wind, feet, and light through leaves.
void living(Lighting& light, Jobs& jobs) {
    Target target(W / 2, H / 2);
    std::vector<LitVertex> tuft;
    for (int i = 0; i < 24; i++) { // Blades of four triangles.
        const float a = float(i) * 2.4f, x = std::cos(a * 1.7f) * .2f, z = std::sin(a * 3.1f) * .2f, c = std::cos(a) * .02f, s = std::sin(a) * .02f;
        for (auto [w0, y0, w1, y1] : {std::array{1.f, 0.f, .7f, .35f}, {.7f, .35f, 0.f, .7f}}) {
            const LitVertex p{{x - c * w0, y0, z - s * w0}, {0, 1, 0}, 0, 0, {1, 0, 0, 1}, {150, 190, 90, 255}};
            auto q = p, r = p, t = p;
            q.pos = {x + c * w0, y0, z + s * w0}, r.pos = {x + c * w1, y1, z + s * w1}, t.pos = {x - c * w1, y1, z - s * w1};
            tuft.insert(tuft.end(), {p, q, r, p, r, t});
        }
    }
    light.setMesh("@tuft", tuft, false);
    Level l;
    l.lights.clear(), l.sun = {.3f, .8f, .5f};
    auto ground = thing("Ground"), grass = thing("Grass");
    ground.model = "@terrain", ground.material.color = {.2f, .15f, .1f}, ground.material.roughness = grass.material.roughness = 1, ground.material.metallic = grass.material.metallic = 0;
    grass.model = "@tuft", grass.visible = grass.cast = false, grass.material.thin = .5f;
    Terrain t(64, 64);
    t.kinds = {{.object = 1, .distance = 25, .sway = .2f, .density = 5, .gather = 0}};
    ground.terrain = std::make_shared<Terrain>(t), l.objects = {ground, grass}, l.look.lively = true, l.look.antialias = false;
    const Camera cam{.eye = {0, 1.6f, -5}, .target = {0, .3f, 0}, .farPlane = 100};
    Air air{.seconds = 3, .breeze = 0};
    Stats stats;
    auto shoot = [&](int frames = 3) {
        light.air(air);
        for (int i = 0; i < frames; i++)
            stats = light.render(l, l.matrices(), cam, target.width, target.height, l.look, 0, target.buffer.idx), i + 1 < frames ? void(bgfx::frame()) : void();
        return target.read();
    };
    auto off = [](const Picture& a, const Picture& b) {
        double sum = 0;
        for (size_t i = 0; i < a.size(); i++)
            sum += i % 4 != 3 ? std::abs(a[i] - b[i]) : 0;
        return sum / double(a.size()) * 4 / 3;
    };
    light.plantsOnCard(SIZE_MAX), light.prepare(l, jobs);
    const auto still = shoot();
    const auto many = light.coverStats();
    CHECK(many.plants > 5000 && off(still, shoot()) < .01);
    light.plantsOnCard(1); // The graphics card and the processor choose the same.
    const double chosen = off(still, shoot(6));
    l.look.ssao = false; // Without the depth pass, whose plants must stand in the same place.
    const double flat = off(still, shoot());
    l.look.ssao = true, l.look.aoStrength = 0;
    const auto deep = shoot();
    l.look.ssao = false;
    const double same = off(deep, shoot());
    l.look.ssao = true, l.look.aoStrength = 1.2f;
    air.seconds = 4, air.carried = 9, air.breeze = 9;
    const double blown = off(still, shoot());
    air = {.seconds = 3, .breeze = 0};
    CHECK(off(still, shoot()) < .3);
    light.push({{0, 0, 0, .6f}});
    const auto stood = shoot(2);
    light.push({}); // They still lie, and then they do not.
    const double lying = off(still, shoot(1));
    for (int i = 0; i < 40; i++)
        air.seconds += .5f, light.air(air), light.render(l, l.matrices(), cam, target.width, target.height, l.look, 0, target.buffer.idx), bgfx::frame();
    air.seconds = 3;
    const double after = off(still, shoot());
    print("cover:", many.plants, "plants, card", chosen, "without depth", flat, same, "wind", blown, "feet", off(still, stood), lying, "later", after);
    CHECK(chosen < .4 && same < .05 && blown > 1 && off(still, stood) > .15 && lying > .1 && after < .3);
    // Less of it: those that stay are where they were, and a stroke takes the rest.
    light.grass({.density = 40}, 0, false), shoot();
    CHECK(std::abs(double(light.coverStats().plants) / double(many.plants) - .4) < .05);
    light.grass({}, 0, false);
    t.apply({.kind = Terrain::Brush::Kind::Grow, .radius = 90, .amount = -8}), t.apply({.kind = Terrain::Brush::Kind::Grow, .radius = 90, .amount = -8}), l.objects[0].terrain = std::make_shared<Terrain>(t);
    light.prepare(l, jobs), shoot();
    CHECK(light.coverStats().plants < many.plants / 20);
    // A leaf before the sun: light comes through, but not through a wall behind it, and never more than white.
    Level leaf;
    leaf.lights.clear(), leaf.sun = {0, .25f, 1}, leaf.sunlight = 3, leaf.ambient = 0, leaf.zenith = leaf.horizon = leaf.ground = 0x000000;
    auto card = thing("Leaf", {0, 1.2f, 0}, {1.5f, 1.5f, .01f}), wall = thing("Wall", {0, 3, 4}, {20, 14, .5f}, Body::Fixed);
    card.model = "@box", card.material.color = {.5f, .8f, .3f}, card.material.metallic = 0, card.material.roughness = 1, card.cast = false, wall.visible = false;
    leaf.objects = {card, wall}, leaf.look.bloom = 0, leaf.look.ssao = false;
    light.prepare(leaf, jobs);
    auto bright = [&](float thin, bool behind) {
        leaf.objects[0].material.thin = thin, leaf.objects[1].visible = behind;
        const Camera at{.eye = {0, 1.2f, -3}, .target = {0, 1.2f, 0}};
        for (int i = 0; i < 2; i++)
            light.render(leaf, leaf.matrices(), at, target.width, target.height, leaf.look, 0, target.buffer.idx), i ? void() : void(bgfx::frame());
        const auto p = target.read();
        return int(p[(size_t(H / 4) * W / 2 + W / 4) * 4 + 1]);
    };
    const int dark = bright(0, false), through = bright(1, false), shut = bright(1, true);
    print("a leaf before the sun", dark, "thin", through, "with a wall behind", shut);
    CHECK(dark < 12 && through > 60 && through < 250 && shut < 12);
}
struct Tests {
    fs::path runtime;
    std::string name; // Of the graphics API, for the files.
    fs::path folder;  // For pictures. Empty: none.
    Lighting light{runtime / "shaders"};
    bool counted = (light.plantsOnCard(SIZE_MAX), true); // The numbers of plants are only known when the processor picks them.
    Jobs jobs{};
    Target target{W, H};
    Level forest;
    std::vector<Matrix> poses;
    Camera cam;
    bool smooth = true;
    std::function<void(int)> move; // Before each picture, with its number from -40 on.
    Shot full, levels, flat;       // All in full, with levels of detail, and also with impostors.
    void use(const Level& level) { forest = level, poses = forest.matrices(), light.prepare(forest, jobs); }
    Shot shoot(float detail, bool pictures, const std::string& file, int frames = 40) {
        Level drawn = forest;
        for (auto& o : drawn.objects)
            o.impostor = o.impostor && pictures;
        light.detail(detail);
        Shot s;
        PostSettings post;
        post.antialias = smooth;
        std::vector<double> gpu, submit;
        // Let asynchronous GPU timings settle after switching modes and baking the atlases.
        for (int i = frames < 40 ? 0 : -40; i < frames; i++) {
            const auto begin = now();
            if (move)
                move(i);
            s.stats = light.render(drawn, poses, cam, W, H, post, 0, target.buffer.idx);
            const double took = since(begin);
            if (i < frames - 1)
                bgfx::frame();
            auto b = bgfx::getStats();
            if (i >= 0)
                submit.push_back(took), gpu.push_back(double(b->gpuTimeEnd - b->gpuTimeBegin) * 1000 / double(b->gpuTimerFreq));
        }
        s.pixels = target.read();
        if (!folder.empty())
            savePng({W, H, s.pixels}, folder / (name + "-" + file + ".png"));
        auto middle = [](std::vector<double>& v) { std::sort(v.begin(), v.end()); return v[v.size() / 2]; };
        print(file, s.stats.draws, "draws", s.stats.triangles, "triangles", s.stats.impostors, "impostors", middle(gpu), "ms GPU", middle(submit), "ms to submit");
        return s;
    }
    // Leaves in impostors are as bright and about as crisp as those of meshes. The mixed normals and FXAA would change that.
    void fromHigh() {
        const Camera old = cam;
        cam.eye = {0, 60, -90}, cam.target = {0, 0, 20};
        light.plantLimit(10000);
        const auto look = [&](bool pictures) {
            const auto pixels = shoot(1, pictures, pictures ? "high-impostors" : "high-levels", 3).pixels;
            double mean = 0, edges = 0;
            for (size_t i = 0; i + 4 < pixels.size(); i++)
                if (i % 4 != 3)
                    mean += pixels[i], edges += std::abs(pixels[i] - pixels[i + 4]);
            return std::pair{mean / (3. * W * H), edges / (3. * W * H)};
        };
        const auto mesh = look(false), flat = look(true);
        print("from high: brightness", mesh.first, flat.first, "edges", mesh.second, flat.second);
        CHECK(std::abs(flat.first / mesh.first - 1) < .02 && flat.second > .7 * mesh.second); // Vulkan shows all pictures a little softer.
        cam = old, light.plantLimit(390);
    }
    void compareModes() {
        full = shoot(0, true, "full"), levels = shoot(1, false, "levels"), flat = shoot(1, true, "impostors");
        const double a = differ(full, levels), b = differ(full, flat);
        print("mean difference from full: levels", a, "impostors", b);
        CHECK(full.stats.objects == levels.stats.objects && full.stats.objects == flat.stats.objects && !flat.stats.dropped);
        CHECK(!full.stats.impostors && !levels.stats.impostors && a < 3 && b < 6);
        // Wireframe builds its own edge indices from the same LOD ranges.
        light.show(View::Wireframe);
        const auto wire = shoot(1, true, "wire", 3);
        light.show(View::Shaded);
        CHECK(!wire.stats.impostors && wire.stats.triangles + waters() * (128 * 128 * 2 - 12) == levels.stats.triangles && !wire.stats.dropped); // It shows water as its box, without waves.
        CHECK(differ(levels, wire) > .01);
    }
    uint32_t waters() const {
        return uint32_t(std::ranges::count_if(forest.objects, [](auto& o) { return !o.components.empty() && o.components[0].type == "Water"; }));
    }
    void checkOcclusion(const Shot& culled) {
        light.impostorOcclusion(false);
        const auto reference = shoot(1, true, "unculled", 5);
        light.impostorOcclusion(true);
        CHECK(culled.stats.passes == reference.stats.passes + (waters() ? 0 : 1)); // Water needs the copy of the depth anyway.
        CHECK(culled.stats.triangles == reference.stats.triangles);
        // The two shaders can round a few values differently. A lost pixel of a tree would change much more.
        int other = 0, most = 0;
        for (size_t i = 0; i < culled.pixels.size(); i++)
            if (const int by = std::abs(culled.pixels[i] - reference.pixels[i]))
                other++, most = std::max(most, by);
        print("without the copy of the depth", other, "values differ, by at most", most);
        CHECK(other < 20 && most <= 3);
    }
    // The depth prepass saves light on hidden leaves, so it must stay when the player turns AO off.
    void checkPrepass() {
        PostSettings post;
        post.antialias = false, post.aoStrength = 0; // The AO passes run, and change nothing.
        auto draw = [&] {
            for (int i = 0; i < 4; i++) {
                if (i)
                    bgfx::frame();
                levels.stats = light.render(forest, poses, cam, W, H, post, 0, target.buffer.idx);
            }
            return Shot{target.read(), levels.stats};
        };
        const auto kept = levels.stats;
        const auto with = draw();
        light.graphics({.occlusion = 0});
        const auto off = draw();
        light.graphics({});
        post.ssao = false;
        const auto none = draw();
        levels.stats = kept;
        print("AO off:", off.stats.passes, "of", with.stats.passes, "passes, mean difference", differ(with, off));
        CHECK(off.stats.passes + 2 == with.stats.passes && off.stats.draws == with.stats.draws && differ(with, off) < .01);
        CHECK(none.stats.passes == off.stats.passes && none.stats.draws == off.stats.draws && differ(with, none) < .01);
    }
    void plantLimits(), grassAndWind(), textureSizes(), onCard(), plants(), newTextures(), fades(), above();
};
void Tests::plantLimits() {
    light.fullTextureDistance(1);
    CHECK(differ(flat, shoot(1, true, "textures-near", 5)) < .01);
    light.fullTextureDistance(50);
    const auto sharp = shoot(1, true, "textures-50m");
    CHECK(sharp.stats.triangles == flat.stats.triangles && differ(flat, sharp) > .1);
    light.fullTextureDistance(0);
    light.plantLimit(0);
    const auto bare = shoot(1, true, "no-trees");
    light.plantLimit(5000);
    const auto half = shoot(1, true, "5000-trees");
    light.plantLimit(10000);
    const auto dense = shoot(1, true, "10000-trees");
    checkOcclusion(dense);
    checkPrepass();
    CHECK(!half.stats.dropped && !dense.stats.dropped);
    CHECK(bare.stats.objects < flat.stats.objects && flat.stats.objects < half.stats.objects && half.stats.objects < dense.stats.objects);
    CHECK(differ(bare, flat) > 1 && differ(flat, dense) > .01);
    light.plantLimit(390);
    CHECK(differ(flat, shoot(1, true, "restored", 5)) < .01);
}
void Tests::grassAndWind() {
    // Keep tree poses fixed to isolate the blade motion and cost.
    CHECK(light.hasGrass());
    GrassSettings grass;
    move = [&](int i) { light.grass(grass, (i + 40) / 30.f, true); };
    grass.density = 0;
    const auto none = shoot(1, true, "grass-off");
    grass.density = 50;
    const auto sparse = shoot(1, true, "grass-half");
    grass.density = 100;
    const auto moving = shoot(1, true, "grass-wind");
    CHECK(none.stats.triangles < sparse.stats.triangles && sparse.stats.triangles < moving.stats.triangles);
    CHECK(moving.stats.triangles == flat.stats.triangles && differ(flat, moving) > .01);
    grass.height = 2;
    const auto tall = shoot(1, true, "grass-tall");
    grass.height = 1, grass.width = 2;
    const auto wide = shoot(1, true, "grass-wide");
    CHECK(differ(moving, tall) > .01 && differ(moving, wide) > .01);
    grass = {};
    const auto sway = std::exchange(move, {});
    light.grass(grass, 1, true);
    const auto paused = shoot(1, true, "grass-paused", 5);
    CHECK(differ(moving, paused) > .01 && differ(paused, shoot(1, true, "grass-held", 5)) < .01);
    Physics physics(forest);
    Components wind(forest, physics);
    CHECK(wind.running() > 0);
    steps(wind, 120);
    const auto rest = std::exchange(poses, physics.matrices());
    size_t trees = 0, branches = 0, sways = 0;
    for (size_t i = 0; i < poses.size(); ++i) {
        auto& o = forest.objects[i];
        auto changed = [&](int start, int end) {
            for (int j = start; j < end; ++j)
                if (std::abs(poses[i].m[j] - rest[i].m[j]) > .00001f)
                    return true;
            return false;
        };
        if (o.parent < 0)
            CHECK(!changed(12, 15));
        if (o.components.empty() || o.components[0].type != "WindSwayComponent") { // The campfire and the stream stand still.
            CHECK(!changed(0, 16));
        } else if (sways++; changed(0, 12))
            (o.parent < 0 ? trees : branches)++;
    }
    move = [&](int i) { sway(i), steps(wind, 4), poses = physics.matrices(); };
    const auto gust = shoot(1, true, "wind");
    print(trees, "tree templates and", branches, "branches moved, image change", differ(flat, gust));
    CHECK(trees && branches && trees + branches == sways && wind.running() == sways + 6 && differ(flat, gust) > .01);
    move = {}, poses = rest;
}
// Own pictures of 2048 x 2048: one with holes, one inside a model file and one of bumps. The engine makes their sizes and compresses them, keeps
// them for the next start, and stays below a limit of memory.
void ownPictures(const fs::path& runtime, const std::string& api) {
    constexpr int size = 2048;
    const auto root = fs::absolute("own-pictures-" + api);
    fs::remove_all(root), fs::create_directories(root);
    auto made = [&](auto color) {
        Image image{size, size, std::vector<uint8_t>(size_t(size) * size * 4)};
        inParts(size, [&](size_t from, size_t to) {
            for (size_t y = from; y < to; y++)
                for (size_t x = 0; x < size; x++) {
                    const std::array<float, 4> c = color(float(x) / size, float(y) / size);
                    for (int k = 0; k < 4; k++)
                        image.pixels[(y * size + x) * 4 + size_t(k)] = uint8_t(std::clamp(c[size_t(k)], 0.f, 1.f) * 255 + .5f);
                }
        });
        return image;
    };
    auto wave = [](float x, float y, float n) { return .5f + .25f * std::sin(x * n) + .25f * std::cos(y * n * 1.3f + x * n * .4f); };
    std::vector<Image> images{
        made([&](float x, float y) { const float a = wave(x, y, 90), b = wave(y, x, 400); return std::array{.3f + .5f * a, .25f + .3f * b, .2f + .2f * a * b, 1.f}; }),
        made([&](float x, float y) { const float a = wave(x, y, 60); return std::array{.2f, .3f + .4f * a, .1f, std::clamp((a - .4f) * 12, 0.f, 1.f)}; }),
        made([&](float x, float y) { const float a = wave(x, y, 200); return std::array{.6f * a, .5f, .3f + .4f * wave(y, x, 30), 1.f}; }),
        made([](float x, float y) {
            const float dx = .5f * std::cos(x * 150), dy = .4f * std::sin(y * 210), l = std::sqrt(dx * dx + dy * dy + 1);
            return std::array{.5f + .5f * dx / l, .5f + .5f * dy / l, .5f + .5f / l, 1.f};
        })};
    std::vector<std::string> files;
    for (size_t i = 0; i < images.size(); i++)
        files.push_back((root / (std::to_string(i) + ".png")).string());
    eachAtOnce(images.size(), [&](size_t i) { savePng(images[i], files[i]); });
    { // The third goes into a GLB: a header, a part of text and a part of bytes.
        auto bytes = readFile(files[2]);
        const size_t length = bytes.size();
        bytes.resize((length + 3) / 4 * 4);
        auto text = std::format(R"({{"asset":{{"version":"2.0"}},"buffers":[{{"byteLength":{}}}],"bufferViews":[{{"buffer":0,"byteLength":{}}}],"images":[{{"bufferView":0,"mimeType":"image/png"}}]}})", bytes.size(), length);
        text.resize((text.size() + 3) / 4 * 4, ' ');
        std::string glb;
        auto number = [&](size_t v) { for (int i = 0; i < 4; i++) glb += char(v >> 8 * i); };
        number(0x46546C67), number(2), number(28 + text.size() + bytes.size());
        number(text.size()), number(0x4E4F534A), glb += text;
        number(bytes.size()), number(0x004E4942), glb += bytes;
        files[2] = (root / "part.glb").string(), writeFile(files[2], glb), files[2] += "#image0";
    }
    auto scene = [&](bool plain) {
        Level l;
        for (int i = 0; i < 3; i++) {
            auto& o = l.objects.emplace_back(thing("Wall", {i * 2.05f - 2.05f, 0, 0}, {2, 2, 2}));
            o.model = "@box", o.material.roughness = .8f, o.material.metallic = 0;
            o.material.texture = plain ? "@plain" + std::to_string(i) : files[size_t(i)];
        }
        l.objects[0].material.normal = plain ? "@plain3" : files[3];
        return l;
    };
    Camera cam;
    cam.eye = {0, 0, -3.2f}, cam.target = {};
    Target target(W, H);
    auto pictures = [&](const Lighting& light) {
        size_t all = 0;
        for (auto& m : light.memory())
            all += m.kind == "Picture" ? m.bytes : 0;
        return all;
    };
    auto settle = [&](Lighting& light, const Level& l) {
        for (int i = 0; i < 3; Sleep(1))
            draw(light, l, cam, target), i = light.poll() ? 0 : i + 1;
        draw(light, l, cam, target);
        return target.read();
    };
    Jobs jobs;
    Shot views[3];
    size_t bytes[3];
    double took[3];
    for (int run = 0; run < 3; run++) { // As before, the first start and the second one.
        pictureFolder(run ? root / "kept" : fs::path{});
        Lighting light(runtime / "shaders");
        const auto l = scene(!run);
        if (!run)
            for (size_t i = 0; i < images.size(); i++)
                light.setImage("@plain" + std::to_string(i), images[i]);
        const auto start = now();
        light.prepare(l, jobs), took[run] = since(start);
        views[run].pixels = settle(light, l), bytes[run] = pictures(light);
        savePng({W, H, views[run].pixels}, root / ("view" + std::to_string(run) + ".png"));
        if (run)
            for (auto& f : files)
                CHECK(light.textureSize(f) == size);
    }
    print("own pictures", bytes[0] >> 20, "MB before,", bytes[1] >> 20, "MB now, first start", took[1], "ms, second", took[2], "ms, difference", differ(views[0], views[1]));
    CHECK(bytes[1] < bytes[0] * .3 && differ(views[0], views[1]) < 1 && differ(views[1], views[2]) < .01 && took[2] * 5 < took[1]);
    double start[3];
    for (int run = 0; run < 3; run++) { // The forest, in the same way.
        bgfx::frame(); // Frees what the renderer before had.
        pictureFolder(run ? root / "forest" : fs::path{}), releaseImports();
        Lighting light(runtime / "shaders");
        const auto l = Level::load(runtime / "assets/Forest.level");
        const auto begin = now();
        light.prepare(l, jobs), start[run] = since(begin);
    }
    print("forest: without kept files", start[0], "ms, first start", start[1], "ms, second", start[2], "ms");
    CHECK(start[2] * 2 < start[1]);
    pictureFolder(root / "kept");
    // Forty large ones, in a row away from the camera, with 64 MB.
    Lighting light(runtime / "shaders");
    constexpr size_t limit = size_t(64) << 20;
    light.textureMemory(limit), light.textureQuality(size);
    Level many;
    for (int i = 0; i < 40; i++) {
        const auto file = root / ("copy" + std::to_string(i) + ".png");
        fs::copy_file(files[size_t(i % 2)], file);
        auto& o = many.objects.emplace_back(thing("Wall", {(i % 2) * 3.f - 1.5f, 0, float(i)}, {2, 2, .1f}));
        o.model = "@box", o.material.texture = file.string();
    }
    cam.eye = {0, .5f, -2.5f}, cam.target = {0, 0, 10};
    light.request(many, jobs);
    size_t most = 0;
    for (int i = 0; i < 3; Sleep(1))
        draw(light, many, cam, target), i = light.poll() ? 0 : i + 1, most = std::max(most, pictures(light));
    const int near0 = light.textureSize(many.objects[0].material.texture), far0 = light.textureSize(many.objects[39].material.texture);
    print("forty pictures: at most", most >> 20, "MB, in the end", pictures(light) >> 20, "MB, the nearest", near0, "the farthest", far0);
    CHECK(most <= limit && near0 >= 1024 && far0 <= 256 && far0 > 0);
    light.textureMemory(size_t(8) << 20); // Less while it runs.
    for (int i = 0; i < 3; Sleep(1))
        draw(light, many, cam, target), i = light.poll() ? 0 : i + 1;
    CHECK(pictures(light) <= size_t(8) << 20 && light.textureSize(many.objects[0].material.texture) >= light.textureSize(many.objects[39].material.texture));
    // The folder cleans itself, and can be missing or damaged.
    auto kept = [&] { size_t n = 0, all = 0; for (auto& e : fs::directory_iterator(root / "kept")) n += e.path().extension() == ".picture", all += e.file_size(); return std::pair{n, all}; };
    CHECK(kept().first == 4);
    pictureFolder(root / "kept", 12 << 20);
    CHECK(kept().second <= 12 << 20);
    for (auto& e : fs::directory_iterator(root / "kept"))
        std::ofstream(e.path()) << "damaged";
    Lighting again(runtime / "shaders");
    cam.eye = {0, 0, -3.2f}, cam.target = {};
    again.prepare(scene(false), jobs);
    CHECK(differ(views[1], Shot{settle(again, scene(false))}) < .01);
    pictureFolder({});
    fs::remove_all(root);
}
// Textures in sizes: the nearest object and the quality decide.
void Tests::textureSizes() {
    auto settle = [&] {
        for (int i = 0; i < 2;) { // Until nothing new is asked for.
            draw(light, forest, cam, target);
            i = light.poll() ? 0 : i + 1;
            Sleep(1);
        }
    };
    auto used = [] { return double(bgfx::getStats()->gpuMemoryUsedByType[bgfx::MemoryType::Texture]) / 1e6; }; // MB.
    std::string stone, tree;
    for (auto& o : forest.objects)
        if (o.parent < 0 && o.model.find("stone.glb") != o.model.npos)
            stone = o.material.texture, cam.target = o.transform.position;
        else if (o.model.find("tree.glb") != o.model.npos)
            tree = o.material.texture;
    cam.eye = cam.target + Vec3{-2, .5f, 0};
    Shot before;
    for (auto& quality : textureQualities) {
        light.textureQuality(quality.size);
        const auto start = now();
        settle();
        const double took = since(start), memory = used();
        const auto view = shoot(0, false, "textures-" + std::string(quality.name), 3);
        print("quality", quality.name, "stone", light.textureSize(stone), "tree", light.textureSize(tree), memory, "MB, loaded in", took, "ms");
        CHECK(memory < 200); // Large ones are compressed: 451 MB without.
        CHECK(light.textureSize(stone) == quality.size);
        if (!before.pixels.empty())
            CHECK(differ(before, view) > .05 && differ(before, view) < 6); // And still the same picture.
        before = view;
    }
    light.textureQuality(textureQualities[normalTextures].size), settle();
    cam.eye.y += 300;
    const auto large = shoot(0, false, "textures-far-large", 3);
    settle();
    const auto after = shoot(0, false, "textures-far-small", 3);
    print("from 300 m: stone", light.textureSize(stone), used(), "MB, difference", differ(large, after));
    CHECK(light.textureSize(stone) <= 128 && differ(large, after) < 1.5); // One step of 255: the blocks of a large one round otherwise than a small one.
}
bool empty(const Shot& s, size_t x, size_t y) { // Shows the color of the background, see nothing below.
    auto* p = &s.pixels[(y * W + x) * 4];
    return p[0] > 200 && p[1] < 60 && p[2] > 200;
}
constexpr uint32_t nothing = 0xff00ffff;
// The same places as objects and as plants must give the same shapes. Then many more than a level can hold.
void Tests::onCard() { // The graphics card picks the same plants, from near and far, with shadows, wind, detail groups and a limit.
    auto compare = [&](const char* what) {
        const auto before = shoot(1, true, "processor", 60);
        light.plantsOnCard(0);
        const auto after = shoot(1, true, "card", 60);
        light.plantsOnCard(SIZE_MAX);
        size_t off = 0;
        for (size_t i = 0; i < before.pixels.size(); i++)
            off += before.pixels[i] != after.pixels[i];
        if (off && !folder.empty())
            fs::copy_file(folder / (name + "-processor.png"), folder / (name + "-processor-" + what + ".png"), fs::copy_options::overwrite_existing), fs::copy_file(folder / (name + "-card.png"), folder / (name + "-card-" + what + ".png"), fs::copy_options::overwrite_existing);
        print("plants on the card,", what, "- bytes that differ:", off, "of", before.pixels.size());
        CHECK(!before.stats.plants && after.stats.plants > 1000 && after.stats.objects + 1000 < before.stats.objects && off < before.pixels.size() / 1000 && differ(before, after) < .01);
    };
    const auto was = cam;
    const auto keep = forest;
    compare("the forest");
    cam.eye = {40, 30, -120}, cam.target = {20, 0, 0};
    compare("from above");
    cam = was;
    Terrain t = *forest.objects[0].terrain;
    for (auto& k : t.kinds)
        k.sway = .1f;
    forest.objects[0].terrain = std::make_shared<Terrain>(t);
    compare("wind");
    forest.objects[1].details = {{DetailStep::Show::Mesh, .2f, 2}, {DetailStep::Show::Impostor, .08f}, {DetailStep::Show::Nothing, .02f}};
    compare("detail groups");
    light.plantLimit(20000);
    compare("a limit");
    light.plantLimit(Terrain::mostPlants);
    forest = keep, poses = forest.matrices();
    const auto all = shoot(1, true, "all-pictures", 5);
    for (auto& o : forest.objects)
        o.impostorAbove = true;
    compare("pictures from above");
    const auto some = shoot(1, true, "from-above", 5); // The trees on the hill are meshes.
    CHECK(some.stats.objects == all.stats.objects && some.stats.impostors < all.stats.impostors && some.stats.impostors > all.stats.impostors / 2);
    cam.eye = {40, 30, -120}, cam.target = {20, 0, 0};
    compare("pictures from above, seen from above");
    cam = was;
    forest = keep, poses = forest.matrices();
}
void Tests::plants() {
    const auto keep = forest;
    const auto old = cam;
    Object pattern = keep.objects[1];
    pattern.model = "@tree", pattern.material.texture = "@bark", pattern.visible = false;
    pattern.transform = {{3, 40, 5}, {0, .4f, 0}, {1.1f, 1.3f, 1.1f}};
    Object top = pattern; // A child: a stone on top of the tree.
    top.model = "@rock", top.material.texture = "@stone", top.visible = true, top.parent = 1;
    top.transform = {{0, 6, 0}, {.3f, 0, 0}, {.5f, .5f, .5f}};
    Level objects = keep;
    objects.objects = {keep.objects[0], pattern, top};
    auto plants = objects;
    Terrain t = *keep.objects[0].terrain;
    t.kinds = {{1, 12, .7f, 1.4f, 2, 2000}};
    t.plant(0, 0, 0, 230, 2, 5);
    CHECK(t.plants.size() > 400 && t.plants.size() < 1000);
    t.plants.resize(254);
    plants.objects[0].terrain = std::make_shared<Terrain>(t);
    for (auto& p : t.plants) {
        Object o = pattern;
        o.visible = true, o.transform.position = {p.x, t.height(p.x, p.z), p.z};
        o.transform.rotation.y += p.turn, o.transform.scale = o.transform.scale * p.size;
        top.parent = int(objects.objects.size());
        objects.objects.push_back(o), objects.objects.push_back(top);
    }
    light.show(View::Normals);
    use(objects);
    const auto one = shoot(1, true, "as-objects", 5);
    use(plants);
    const auto same = shoot(1, true, "as-plants", 5);
    print("trees as objects and as plants: mean difference", differ(one, same));
    CHECK(same.stats.objects >= one.stats.objects && same.stats.objects <= one.stats.objects + 10 && differ(one, same) < .1 && differ(one, flat) > 1);
    // A plant that is alone in its draw goes another way through the renderer.
    const auto highest = *std::ranges::max_element(t.plants, {}, [&](auto& p) { return t.height(p.x, p.z); });
    CHECK(t.height(highest.x, highest.z) > 1);
    cam.target = {highest.x, t.height(highest.x, highest.z) + 3, highest.z}, cam.eye = cam.target + Vec3{0, 3, -18};
    Object lone = pattern;
    lone.visible = true, lone.transform.position = {highest.x, t.height(highest.x, highest.z), highest.z};
    lone.transform.rotation.y += highest.turn, lone.transform.scale = lone.transform.scale * highest.size;
    top.parent = 3;
    objects.objects.resize(3), objects.objects.push_back(lone), objects.objects.push_back(top);
    t.plants = {highest};
    plants.objects[0].terrain = std::make_shared<Terrain>(t);
    use(objects);
    const auto object = shoot(1, true, "one-object", 5);
    use(plants);
    const auto plant = shoot(1, true, "one-plant", 5);
    print("one tree as an object and as a plant: mean difference", differ(object, plant));
    CHECK(differ(object, plant) < .1);
    cam = old;
    light.show(View::Shaded);
    // A forest with undergrowth.
    t.plants.clear();
    forest.objects[2].transform.position.y = .2f, forest.objects[2].transform.scale = {.2f, .3f, .2f}; // A stone at the foot.
    Object bush = pattern;
    bush.transform.scale = {.35f, .18f, .35f}, bush.cast = false;
    forest.objects.push_back(bush);
    t.kinds = {{1, 3.2f, .6f, 1.4f, .5f, 900}, {3, 1.1f, .6f, 1.4f, .6f, 90}};
    const auto begin = now();
    const auto trees = t.plant(0, 0, 0, 1000, 2, 1), bushes = t.plant(1, 0, 0, 1000, 1, 2);
    print("planted", trees, "trees and", bushes, "bushes in", since(begin), "ms");
    CHECK(trees > 8000 && bushes > 50000);
    forest.objects[0].terrain = std::make_shared<Terrain>(t);
    poses = forest.matrices();
    onCard();
    const auto many = shoot(1, true, "plants");
    checkOcclusion(many);
    CHECK(many.stats.objects > 8000 && many.stats.impostors > 4000 && many.stats.draws < 150 && !many.stats.dropped);
    if (!folder.empty()) {
        cam.eye = {40, 120, -120}, cam.target = {20, 0, 0};
        shoot(1, true, "plants-above", 10);
    }
    // Holes show the color of the empty background. Below the horizon there must be none.
    cam.clear = nothing, cam.eye = {0, 90, -230}, cam.target = {0, 0, -30};
    light.show(View::Normals);
    const auto down = shoot(1, true, "holes", 5);
    size_t holes = 0;
    for (size_t y = H * 3 / 8; y < H * 5 / 8; y++) // The middle, where the ground is behind every pixel.
        for (size_t x = W / 4; x < W * 3 / 4; x++)
            holes += empty(down, x, y);
    print(holes, "holes");
    CHECK(!holes);
    light.show(View::Shaded);
    cam = old;
    use(keep);
}
void Tests::newTextures() {
    light.setImage("@bark", paint([](int, int) { return std::array{.9f, .1f, .1f, 1.f}; }));
    const auto autumn = shoot(1, true, "autumn", 5); // The impostors must follow the new texture.
    CHECK(autumn.stats.impostors == flat.stats.impostors && differ(autumn, flat) > 3);
    // An impostor has no maps for textures that its object does not have. White ones must look the same.
    light.setImage("@white", paint([](int, int) { return std::array{1.f, 1.f, 1.f, 1.f}; }));
    for (auto& o : forest.objects)
        o.material.emissive = {.1f, .2f, .3f};
    const auto plain = shoot(1, true, "white-none", 8);
    CHECK(differ(autumn, plain) > 1);
    for (bool all : {false, true}) {
        for (auto& o : forest.objects)
            o.material.occlusion = o.material.surface = "@white", o.material.emission = all ? "@white" : "";
        const auto white = shoot(1, true, all ? "white-all" : "white-surface", 8);
        CHECK(white.stats.impostors == plain.stats.impostors && differ(plain, white) < .01);
    }
}
// One tree on its way: mesh, then both without holes, then only the impostor.
void Tests::fades() {
    constexpr size_t tree = 1;
    for (auto& o : forest.objects)
        o.visible = false;
    auto& object = forest.objects[tree];
    object.visible = true;
    smooth = false; // FXAA mixes the background into the edge.
    cam.clear = nothing, cam.target = cam.eye = object.transform.position, cam.eye.z -= 100;
    light.show(View::Normals);
    shoot(1, true, "fade-size", 3);
    const float limit = 100 * light.detailOf(tree).size * H / 144; // Where the impostor is alone.
    auto at = [&](float larger, float detail, bool pictures, const char* file) {
        cam.eye.z = cam.target.z - limit / larger;
        return shoot(detail, pictures, file, 5);
    };
    const auto close = at(1.2f, 1, true, "fade-near"), both = at(1.05f, 1, true, "fade-both"), mesh = at(1.05f, 1, false, "fade-mesh");
    const auto alone = at(1.05f, 1.2f, true, "fade-impostor"), away = at(.95f, 1, true, "fade-far");
    CHECK(!close.stats.impostors && close.stats.objects == 1 && away.stats.impostors == 1 && away.stats.triangles == 2);
    CHECK(both.stats.impostors == 1 && both.stats.objects == 1 && both.stats.triangles == mesh.stats.triangles + 2 && alone.stats.triangles == 2);
    auto whole = [&](const Shot& a, const Shot& b, const Shot& mix) {
        size_t shown = 0, holes = 0;
        for (size_t y = 0; y < H; y++)
            for (size_t x = 0; x < W; x++)
                if (!empty(a, x, y) && !empty(b, x, y))
                    shown++, holes += empty(mix, x, y);
        print("changing:", shown, "pixels", holes, "holes, from the first", differ(mix, a), "from the second", differ(mix, b));
        CHECK(shown > 100 && !holes && differ(mix, a) > 0 && differ(mix, b) > 0);
    };
    whole(mesh, alone, both);
    // The steps of a detail group: another mesh, then nothing.
    const float size = light.detailOf(tree).size;
    object.details = {{Show::Mesh, size, 0, "@rock"}, {Show::Nothing, size / 4}};
    const auto mixed = shoot(1, false, "fade-steps", 5);
    light.forceDetail(std::pair{tree, 0});
    const auto first = shoot(1, false, "fade-first", 5);
    light.forceDetail(std::pair{tree, 1});
    const auto second = shoot(1, false, "fade-second", 5);
    light.forceDetail({});
    whole(first, second, mixed);
    cam.eye.z = cam.target.z - (cam.target.z - cam.eye.z) * 4;
    const auto leaving = shoot(1, false, "fade-leaving", 5);
    CHECK(mixed.stats.objects == 1 && leaving.stats.objects == 1 && leaving.stats.triangles > 0 && light.detailOf(tree).size < size / 3);
    // Opened for the player: half of the pixels, none, and a hole only while somebody stands behind it.
    object.details.clear(), object.model = "@rock", object.transform.rotation = {}, object.transform.scale = {4, 4, .4f};
    cam.eye.z = cam.target.z - 12;
    auto drawn = [&](float open, float behind, const char* file) {
        object.open = open, forest.hole = {object.transform.position + Vec3{0, -1, behind}, .75f};
        const auto shot = shoot(1, false, file, 5);
        size_t n = 0;
        for (size_t y = 0; y < H; y++)
            for (size_t x = 0; x < W; x++)
                n += !empty(shot, x, y);
        return n;
    };
    const auto all = drawn(0, 0, "open-0"), half = drawn(.5f, 0, "open-half"), none = drawn(1, 0, "open-1"), holed = drawn(-1, 3, "open-hole"), front = drawn(-1, -3, "open-front");
    print("opened:", all, "pixels", half, none, holed, front);
    CHECK(all > 1000 && std::abs(float(half) / float(all) - .5f) < .05f && !none && holed < all * 99 / 100 && holed > all / 2 && front == all);
    // Somebody who moves has bones and is drawn alone: away from the middle on.
    RigSkin skin;
    skin.vertices = readModel("@box"), skin.nodes = {0}, skin.binds = {Matrix{}};
    skin.joints.assign(skin.vertices.size(), {}), skin.weights.assign(skin.vertices.size(), {1, 0, 0, 0});
    light.setSkin("@boned", skin), light.poseMesh("@pose", "@boned", std::vector{Matrix{}});
    object.model = "@pose";
    const auto person = drawn(0, 0, "open-person"), gone = drawn(1, 0, "open-person-away");
    print("opened, with bones:", person, "pixels", gone);
    CHECK(person > 1000 && !gone);
    object.open = 0;
}
// Pictures only from above are nearer to the mesh than those from all sides, and from below the mesh shows.
void Tests::above() {
    const auto keep = forest;
    const auto old = cam;
    auto& object = forest.objects[1];
    for (auto& o : forest.objects)
        o.visible = &o == &object;
    object.details.clear(), object.model = "@tree", object.transform = {}, object.impostor = true;
    poses = forest.matrices();
    light.prepare(forest, jobs);
    smooth = false, cam.clear = nothing, cam.target = {0, 3.2f, 0};
    light.show(View::Normals);
    auto at = [&](float turn, float up, float away) { cam.eye = cam.target + Vec3{std::cos(up) * std::cos(turn), std::sin(up), std::cos(up) * std::sin(turn)} * away; };
    at(0, 0, 100);
    shoot(1, true, "above-size", 3);
    const float away = 100 * light.detailOf(1).size * H / 130; // Smaller than where the pictures begin.
    auto drawn = [&](bool pictures, bool upper) {
        object.impostor = pictures, object.impostorAbove = upper;
        Shot s;
        for (int i = 0; i < 3; i++) // The first one makes the pictures.
            s.stats = light.render(forest, poses, cam, W, H, {.antialias = false}, 0, target.buffer.idx), bgfx::frame();
        s.pixels = target.read();
        return s;
    };
    light.detail(1);
    double sums[3][2]{};
    for (int band = 0; band < 3; band++) // From the side, between, and from high above.
        for (int i = 0; i < 24; i++) {
            at(float(i) * 2.399963f, (float(band) * 30 + 2 + 26 * (float(i) + .5f) / 24) * pi / 180, away);
            const auto mesh = drawn(false, false), whole = drawn(true, false), upper = drawn(true, true);
            CHECK(!mesh.stats.impostors && whole.stats.impostors == 1 && upper.stats.impostors == 1 && upper.stats.triangles == 2);
            sums[band][0] += differ(mesh, whole) / 24, sums[band][1] += differ(mesh, upper) / 24;
        }
    for (int band = 0; band < 3; band++) {
        print("from", band * 30, "to", band * 30 + 30, "degrees above: pictures from all sides differ", sums[band][0], "only from above", sums[band][1]);
        CHECK(sums[band][1] < sums[band][0]);
    }
    for (float up : {-6.f, -14.f, -60.f}) {
        at(1, up * pi / 180, away);
        const auto mesh = drawn(false, false), whole = drawn(true, false), upper = drawn(true, true);
        print(-up, "degrees below:", differ(mesh, whole), differ(mesh, upper));
        CHECK(whole.stats.impostors == 1 && upper.stats.impostors == (up > -10));
        CHECK(up > -10 ? differ(mesh, upper) < 2 * differ(mesh, whole) : mesh.pixels == upper.pixels);
    }
    light.show(View::Shaded);
    smooth = true, cam = old;
    use(keep);
}
int main(int argc, char** argv) {
    if (argc < 3 || argc > 5)
        return 1;
    return withGraphics(argv[1], [&] {
        const fs::path runtime = argv[2];
        if (argc == 5 && *argv[4]) {
            Tests t{.runtime = runtime, .name = argv[1], .folder = argv[3], .cam = {.eye = {0, 7, -13}, .target = {0, 3, 25}, .farPlane = 900}};
            t.use(Level::load(argv[4]));
            t.light.plantLimit(390);
            CHECK(std::ranges::any_of(t.forest.objects, [&](auto& o) { return o.model.ends_with("tree.glb#mesh0.0") && t.light.mesh(o.model); }));
            t.compareModes();
            CHECK(t.flat.stats.impostors > 0 && t.levels.stats.triangles < t.full.stats.triangles && t.flat.stats.triangles < t.levels.stats.triangles);
            t.fromHigh(), t.plantLimits(), t.grassAndWind(), t.textureSizes();
            return;
        }
        const Level forest = syntheticForest();
        {
            Lighting light(runtime / "shaders");
            Jobs jobs;
            terrainChange(light, jobs, forest), groups(light, jobs, forest), living(light, jobs);
        }
        ownPictures(runtime, argv[1]);
        Tests t{.runtime = runtime, .name = argv[1], .folder = argc > 3 ? argv[3] : "", .cam = {.eye = {0, 12, -225}, .target = {0, 8, -100}, .farPlane = 900}};
        t.light.occlusion(false); // The counts are compared, and its hills hide more at full detail.
        setModels(t.light), t.use(forest);
        t.compareModes();
        CHECK(t.flat.stats.impostors > 400);
        CHECK(t.levels.stats.triangles * 3 < t.full.stats.triangles && t.flat.stats.triangles * 10 < t.levels.stats.triangles);
        CHECK(t.flat.stats.draws < 80 && t.levels.stats.draws < 80); // Equal meshes share a draw.
        t.plants(), t.newTextures();
        if (!t.folder.empty()) {
            const auto old = t.cam;
            for (auto name : {"normals", "above"}) {
                t.light.show(*name == 'n' ? View::Normals : View::Shaded);
                t.shoot(0, true, name + std::string("-full"), 3), t.shoot(1, true, name + std::string("-impostors"), 3);
                t.cam.eye = {40, 120, -120}, t.cam.target = {20, 0, 0};
            }
            t.cam = old;
        }
        t.above(), t.fades(); // The last one leaves a mesh that cannot be loaded again.
    });
}
