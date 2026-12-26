// A forest on a hill, drawn in full, with levels of detail, and with impostors. Checks that the pictures agree and that
// the work drops, and prints the times. DetailTests <d3d11|vk|gl> <Runtime folder> [folder for pictures] [Forest.level]
#include <thread>
#include <bgfx/bgfx.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <engine/component.hpp>
#include <fstream>
#include <iostream>
#include <windows.h>
using namespace engine;
#define CHECK(x)                                                                                                       \
    if (!(x))                                                                                                          \
    throw std::runtime_error(#x)
namespace {
constexpr uint16_t W = 1280, H = 720;
constexpr float pi = 3.14159265f;
// A closed surface around the y axis: rings of points from bottom to top.
void lathe(std::vector<LitVertex>& out, int around, int rings, float v0, float v1, auto at) {
    for (int k = 0; k < rings; k++)
        for (int i = 0; i < around; i++) {
            auto point = [&](int a, int b) {
                float u = float(a) / around, t = float(b) / rings;
                auto p = at(u * 2 * pi, t), q = at(u * 2 * pi + .01f, t), r = at(u * 2 * pi, t + .01f);
                Vec3 s{q.x - p.x, q.y - p.y, q.z - p.z}, w{r.x - p.x, r.y - p.y, r.z - p.z};
                Vec3 n{w.y * s.z - w.z * s.y, w.z * s.x - w.x * s.z, w.x * s.y - w.y * s.x};
                float l = std::max(1e-9f, std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z));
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
Image paint(auto color) {
    Image image;
    image.width = image.height = 64;
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) {
            Vec3 c = color(x, y);
            for (float f : {c.x, c.y, c.z, 1.f})
                image.pixels.push_back(uint8_t(std::clamp(f, 0.f, 1.f) * 255));
        }
    return image;
}
struct Shot {
    std::vector<unsigned char> pixels;
    Stats stats;
    double cpu = 0, gpu = 0;
};
Level syntheticForest(Lighting& light) {
    auto begin = std::chrono::steady_clock::now();
    light.setMesh("@tree", tree(), true);
    light.setMesh("@rock", rock(), true);
    std::cout << "levels made in " << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count() << " ms\n";
    for (auto key : {"@tree", "@rock"}) {
        auto info = light.mesh(key);
        CHECK(info && info->levels.size() >= 3 && info->levels[0].triangles == info->triangles);
        std::cout << key;
        for (auto& l : info->levels)
            std::cout << "  " << l.triangles << " (" << l.error << ")";
        std::cout << "\n";
    }
    light.setImage("@bark", paint([](int x, int y) {
        float n = .8f + .2f * std::sin(x * 1.1f + y * .4f);
        return y < 16 ? Vec3{.42f * n, .29f * n, .2f * n} : Vec3{.23f * n, .42f * n + .05f * ((x * 7 + y * 3) % 5), .2f * n};
    }));
    light.setImage("@stone", paint([](int x, int y) { float n = .5f + .1f * std::sin(x * .5f) * std::cos(y * .9f); return Vec3{n, n, n * .95f}; }));
    Level forest;
    forest.lights.clear();
    Object field;
    field.name = "Field", field.model = "@terrain", field.material.roughness = 1, field.material.metallic = 0;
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
// Detail groups: big and small objects at two fields of view, a step for each kind, soft changes, plants, and off at detail 0.
void groups(Lighting& light, Jobs& jobs) {
    auto rt = bgfx::createTexture2D(320, 240, false, 1, bgfx::TextureFormat::RGBA8, BGFX_TEXTURE_RT);
    auto fb = bgfx::createFrameBuffer(1, &rt, true);
    Level l;
    l.shadows = false;
    for (float scale : {1.f, 10.f}) { // Ten times as large at ten times the distance looks the same.
        auto& o = l.objects.emplace_back();
        o.model = "@rock", o.material.texture = "@stone";
        o.transform.position = {scale > 1 ? 12.f : -1.2f, 0, 0}, o.transform.scale = {scale, scale, scale};
        o.details = {{DetailStep::Show::Mesh, .5f, 2}, {DetailStep::Show::Mesh, .2f, 0, "@box"}, {DetailStep::Show::Impostor, .1f}, {DetailStep::Show::Nothing, .02f}};
    }
    light.prepare(l, jobs);
    light.detail(1);
    Camera cam;
    cam.farPlane = 20000;
    auto look = [&](size_t object, float size, float fov = 60) { // Puts the camera where the object fills this part of the height.
        cam.fov = fov, cam.target = l.objects[object].transform.position;
        Stats stats;
        cam.eye = cam.target;
        cam.eye.z -= 100; // To learn the size.
        light.render(l, l.matrices(), cam, 320, 240, {}, 0, fb.idx), bgfx::frame();
        cam.eye.z = cam.target.z - 100 * light.detailOf(object).size / size;
        for (int i = 0; i < 2; i++) // The second one has the impostor.
            stats = light.render(l, l.matrices(), cam, 320, 240, {}, 0, fb.idx), bgfx::frame();
        CHECK(std::abs(light.detailOf(object).size - size) < size * .08f); // Its middle is not quite at its origin.
        return stats;
    };
    for (float fov : {25.f, 60.f, 100.f})
        for (size_t object : {0, 1}) {
            l.objects[1 - object].visible = false;
            for (auto [size, step] : {std::pair{.8f, 0}, {.3f, 1}, {.15f, 2}, {.05f, 3}, {.01f, 4}}) {
                auto stats = look(object, size, fov);
                CHECK(light.detailOf(object).step == step);
                CHECK(step < 2 ? stats.triangles > 12 && stats.triangles <= light.mesh("@rock")->levels[step ? 2 : 0].triangles : stats.triangles == (step == 2 ? 12 : step == 3 ? 2 : 0));
                CHECK(stats.impostors == (step == 3));
            }
            l.objects[1 - object].visible = true;
        }
    // Near a limit both steps are drawn, as one object.
    l.objects[1].visible = false;
    const auto simple = light.mesh("@rock")->levels[2].triangles;
    auto both = look(0, .2f), last = look(0, .1f), leaving = look(0, .02f);
    CHECK(both.triangles == simple + 12 && both.objects == 1 && !both.impostors);
    CHECK(last.triangles == 12 + 2 && last.objects == 1 && last.impostors == 1);
    CHECK(leaving.triangles == 2 && leaving.objects == 1);
    look(0, .3f);
    auto place = [&](float size) { // Without the look from far away, which would be a jump.
        cam.eye.z = cam.target.z - (cam.target.z - cam.eye.z) * light.detailOf(0).size / size;
        light.render(l, l.matrices(), cam, 320, 240, {}, 0, fb.idx), bgfx::frame();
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
    CHECK(light.render(l, l.matrices(), cam, 320, 240, {}, 0, fb.idx).triangles == light.mesh("@rock")->triangles);
    light.detail(1);
    // Plants follow the group of the object that they copy.
    Level woods = syntheticForest(light); // The rocks above let its images go.
    woods.objects.resize(2);
    woods.objects[1].visible = false, woods.objects[1].detailBand = 0; // To count each tree in one step.
    Terrain t(128, 512);
    t.kinds = {{1, 6, 1, 1, 2, 2000}};
    t.plant(0, 0, 0, 200, 1, 5);
    woods.objects[0].terrain = std::make_shared<Terrain>(t);
    cam = {}, cam.eye = {0, 30, -300}, cam.target = {0, 0, 0}, cam.farPlane = 2000;
    auto trees = [&](std::vector<DetailStep> steps) {
        woods.objects[1].details = std::move(steps);
        light.prepare(woods, jobs);
        Stats stats;
        for (int i = 0; i < 3; i++)
            stats = light.render(woods, woods.matrices(), cam, 320, 240, {}, 0, fb.idx), bgfx::frame();
        return stats;
    };
    auto all = trees({}), gone = trees({{DetailStep::Show::Nothing, .5f}}), flat = trees({{DetailStep::Show::Impostor, .5f}});
    CHECK(gone.objects + 100 < all.objects && flat.objects == all.objects && flat.impostors + gone.objects == all.objects);
    bgfx::destroy(fb);
    std::cout << "Detail groups passed\n";
}
// Another scene, or a resized terrain, at the same place in the object list must draw its own plants.
void terrainChange(Lighting& light, Jobs& jobs, const Level& forest) {
    auto rt = bgfx::createTexture2D(320, 240, false, 1, bgfx::TextureFormat::RGBA8, BGFX_TEXTURE_RT);
    auto fb = bgfx::createFrameBuffer(1, &rt, true);
    Camera cam;
    cam.eye = {0, 90, -120}, cam.target = {0, 0, 0}, cam.farPlane = 900;
    auto drawn = [&](int cells, float size, bool plants) {
        Level l = forest;
        l.objects = {forest.objects[0], forest.objects[1]};
        l.objects[1].impostor = l.objects[1].visible = false;
        Terrain t(cells, size);
        t.kinds = {{1, 6, .8f, 1.2f, 2, 2000}};
        if (plants)
            t.plant(0, 0, 0, size / 2, 2, 5);
        l.objects[0].terrain = std::make_shared<Terrain>(t);
        light.prepare(l, jobs);
        auto n = light.render(l, l.matrices(), cam, 320, 240, {}, 0, fb.idx).objects;
        bgfx::frame();
        return n;
    };
    CHECK(drawn(128, 128, true) > drawn(128, 128, false) + 50);
    CHECK(drawn(64, 100, true) > drawn(64, 100, false) + 50);  // Other cells and size.
    CHECK(drawn(64, 128, true) > drawn(64, 128, false) + 50);  // Other size.
    CHECK(drawn(128, 128, true) > drawn(64, 100, false) + 50); // Other cells again.
    CHECK(drawn(64, 100, true) > 50);
    bgfx::destroy(fb);
    std::cout << "plants after a terrain change passed\n";
}
void exercise(const std::filesystem::path& runtime, const std::string& name, const std::filesystem::path& folder, const std::filesystem::path& scene) {
    Jobs jobs;
    if (scene.empty()) {
        Lighting other(runtime / "shaders");
        terrainChange(other, jobs, syntheticForest(other));
        syntheticForest(other), groups(other, jobs);
    }
    Lighting light(runtime / "shaders");
    light.occlusion(!scene.empty()); // The counts of the synthetic forest are compared, and its hills hide more at full detail.
    Level forest = scene.empty() ? syntheticForest(light) : Level::load(scene);
    light.prepare(forest, jobs);
    auto poses = forest.matrices();
    Camera cam;
    cam.eye = {0, 12, -225};
    cam.target = {0, 8, -100};
    cam.farPlane = 900;
    if (!scene.empty()) {
        light.plantLimit(390);
        cam.eye = {0, 7, -13};
        cam.target = {0, 3, 25};
        for (auto& o : forest.objects)
            if (o.model.ends_with("tree.glb#mesh0.0")) {
                auto info = light.mesh(o.model);
                CHECK(info);
                std::cout << o.name << " levels:";
                for (auto& l : info->levels)
                    std::cout << " " << l.triangles;
                std::cout << "\n";
                break;
            }
    }
    auto rt = bgfx::createTexture2D(W, H, false, 1, bgfx::TextureFormat::RGBA8, BGFX_TEXTURE_RT);
    auto fb = bgfx::createFrameBuffer(1, &rt, true);
    auto cpu = bgfx::createTexture2D(W, H, false, 1, bgfx::TextureFormat::RGBA8, BGFX_TEXTURE_BLIT_DST | BGFX_TEXTURE_READ_BACK);
    Components* animation = nullptr;
    Physics* simulation = nullptr;
    GrassSettings grass;
    bool sway = false;
    std::vector<size_t> impostorObjects;
    for (size_t i = 0; i < forest.objects.size(); ++i)
        if (forest.objects[i].impostor)
            impostorObjects.push_back(i);
    const auto waters = std::ranges::count_if(forest.objects, [](auto& o) { return !o.components.empty() && o.components[0].type == "Water"; });
    bool smooth = true;
    auto shoot = [&](float detail, bool pictures, const char* file, int frames = 40) {
        for (auto i : impostorObjects)
            forest.objects[i].impostor = pictures;
        light.detail(detail);
        Shot s;
        PostSettings post;
        post.antialias = smooth;
        std::vector<double> gpu, submit;
        // Let asynchronous GPU timings settle after switching modes and baking the atlases.
        for (int i = frames < 40 ? 0 : -40; i < frames; i++) {
            auto begin = std::chrono::steady_clock::now();
            if (sway)
                light.grass(grass, (i + 40) / 30.f, true);
            if (animation) {
                for (int tick = 0; tick < 4; ++tick)
                    animation->step(1.f / 120);
                poses = simulation->matrices();
            }
            s.stats = light.render(forest, poses, cam, W, H, post, 0, fb.idx);
            if (i >= 0)
                submit.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count());
            if (i == frames - 1)
                bgfx::blit(200, {.handle = cpu}, {.handle = rt});
            else
                bgfx::frame();
            auto b = bgfx::getStats();
            if (i >= 0)
                gpu.push_back(double(b->gpuTimeEnd - b->gpuTimeBegin) * 1000 / double(b->gpuTimerFreq));
        }
        auto middle = [](std::vector<double>& v) { std::sort(v.begin(), v.end()); return v[v.size() / 2]; };
        s.gpu = middle(gpu), s.cpu = middle(submit);
        s.pixels.resize(size_t(W) * H * 4);
        auto ready = bgfx::read({.handle = cpu}, s.pixels.data());
        for (int i = 0; bgfx::frame() < ready; i++)
            CHECK(i < 12);
        if (!folder.empty()) {
            std::ofstream out(folder / (name + "-" + file + ".ppm"), std::ios::binary);
            out << "P6 " << W << " " << H << " 255\n";
            for (size_t i = 0; i < s.pixels.size(); i += 4)
                out.write(reinterpret_cast<char*>(&s.pixels[i]), 3);
        }
        std::cout << file << ": " << s.stats.draws << " draws, " << s.stats.triangles << " triangles, " << s.stats.impostors << " impostors, "
                  << s.gpu << " ms GPU, " << s.cpu << " ms to submit\n";
        return s;
    };
    auto differ = [](const Shot& a, const Shot& b) { // Mean difference of a channel, 0 to 255.
        double sum = 0;
        for (size_t i = 0; i < a.pixels.size(); i++)
            if (i % 4 != 3)
                sum += std::abs(int(a.pixels[i]) - int(b.pixels[i]));
        return sum / (double(W) * H * 3);
    };
    auto checkOcclusion = [&](const Shot& culled) {
        light.impostorOcclusion(false);
        auto reference = shoot(1, true, "unculled", 5);
        light.impostorOcclusion(true);
        CHECK(culled.stats.passes == reference.stats.passes + (waters ? 0 : 1)); // Water needs the copy of the depth anyway.
        CHECK(culled.stats.triangles == reference.stats.triangles);
        CHECK(culled.pixels == reference.pixels);
    };
    auto full = shoot(0, true, "full"), levels = shoot(1, false, "levels"), flat = shoot(1, true, "impostors");
    double a = differ(full, levels), b = differ(full, flat);
    std::cout << "mean difference from full: levels " << a << ", impostors " << b << "\n";
    CHECK(full.stats.objects == levels.stats.objects && full.stats.objects == flat.stats.objects && !flat.stats.dropped);
    // Wireframe builds its own edge indices from the same LOD ranges.
    light.show(Lighting::View::Wireframe);
    auto wire = shoot(1, true, "wire", 3);
    CHECK(!wire.stats.impostors && wire.stats.triangles + uint32_t(waters) * (128 * 128 * 2 - 12) == levels.stats.triangles && // It shows water as its box, without waves.
          !wire.stats.dropped);
    CHECK(differ(levels, wire) > .01);
    light.show(Lighting::View::Shaded);
    if (!scene.empty()) {
        CHECK(!full.stats.impostors && !levels.stats.impostors && flat.stats.impostors > 0);
        CHECK(a < 3 && b < 6 && flat.stats.triangles < levels.stats.triangles);
        CHECK(levels.stats.triangles < full.stats.triangles && flat.stats.triangles < levels.stats.triangles);
        light.fullTextureDistance(1);
        CHECK(differ(flat, shoot(1, true, "textures-near", 5)) < .01);
        light.fullTextureDistance(50);
        auto sharp = shoot(1, true, "textures-50m");
        CHECK(sharp.stats.triangles == flat.stats.triangles && differ(flat, sharp) > .1);
        light.fullTextureDistance(0);
        light.plantLimit(0);
        auto bare = shoot(1, true, "no-trees");
        light.plantLimit(5000);
        auto half = shoot(1, true, "5000-trees");
        light.plantLimit(10000);
        auto dense = shoot(1, true, "10000-trees");
        checkOcclusion(dense);
        CHECK(!half.stats.dropped && !dense.stats.dropped);
        CHECK(bare.stats.objects < flat.stats.objects && flat.stats.objects < half.stats.objects && half.stats.objects < dense.stats.objects);
        CHECK(differ(bare, flat) > 1 && differ(flat, dense) > .01);
        light.plantLimit(390);
        CHECK(differ(flat, shoot(1, true, "restored", 5)) < .01);
        // Keep tree poses fixed to isolate the blade motion and cost.
        CHECK(light.hasGrass());
        sway = true;
        grass.density = 0;
        auto none = shoot(1, true, "grass-off");
        grass.density = 50;
        auto sparse = shoot(1, true, "grass-half");
        grass.density = 100;
        auto moving = shoot(1, true, "grass-wind");
        CHECK(none.stats.triangles < sparse.stats.triangles && sparse.stats.triangles < moving.stats.triangles);
        CHECK(moving.stats.triangles == flat.stats.triangles && differ(flat, moving) > .01);
        grass.height = 2;
        auto tall = shoot(1, true, "grass-tall");
        grass.height = 1;
        grass.width = 2;
        auto wide = shoot(1, true, "grass-wide");
        CHECK(differ(moving, tall) > .01 && differ(moving, wide) > .01);
        grass = {};
        light.grass(grass, 1, true);
        sway = false;
        auto paused = shoot(1, true, "grass-paused", 5);
        CHECK(differ(moving, paused) > .01 && differ(paused, shoot(1, true, "grass-held", 5)) < .01);
        sway = true;
        Physics physics(forest);
        Components wind(forest, physics);
        CHECK(wind.running() > 0);
        for (int tick = 0; tick < 120; ++tick)
            wind.step(1.f / 120);
        auto rest = poses;
        poses = physics.matrices();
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
        animation = &wind;
        simulation = &physics;
        auto gust = shoot(1, true, "wind");
        std::cout << trees << " tree templates and " << branches << " branches moved, image change " << differ(flat, gust) << "\n";
        CHECK(trees && branches && trees + branches == sways && wind.running() == sways + 6 && differ(flat, gust) > .01);
        // Textures in sizes: the nearest object and the quality decide.
        animation = nullptr, simulation = nullptr, sway = false, poses = forest.matrices();
        auto settle = [&] {
            for (int i = 0; i < 2;) { // Until nothing new is asked for.
                light.render(forest, poses, cam, W, H, {}, 0, fb.idx), bgfx::frame();
                i = light.poll() ? 0 : i + 1;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        };
        std::string stone, tree;
        for (auto& o : forest.objects)
            if (o.parent < 0 && o.model.find("stone.glb") != o.model.npos)
                stone = o.material.texture, cam.target = o.transform.position;
            else if (o.model.find("tree.glb") != o.model.npos)
                tree = o.material.texture;
        cam.eye = cam.target, cam.eye.x -= 2, cam.eye.y += .5f;
        Shot views[4];
        for (int q = 0; q < 4; q++) {
            light.textureQuality(textureQualities[q].size);
            auto start = std::chrono::steady_clock::now();
            settle();
            const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(), used = double(bgfx::getStats()->gpuMemoryUsedByType[bgfx::MemoryType::Texture]) / 1e6;
            views[q] = shoot(0, false, ("textures-" + std::string(textureQualities[q].name)).c_str(), 3);
            std::cout << "quality " << textureQualities[q].name << ": stone " << light.textureSize(stone) << ", tree " << light.textureSize(tree) << ", "
                      << used << " MB, loaded in " << took << " s\n";
            CHECK(used < 200); // Large ones are compressed: 451 MB without.
            CHECK((!q || differ(views[q - 1], views[q]) < 6)); // And still the same picture.
            CHECK(light.textureSize(stone) == textureQualities[q].size && (!q || differ(views[q - 1], views[q]) > .05));
        }
        light.textureQuality(textureQualities[normalTextures].size), settle();
        cam.eye.y += 300;
        auto large = shoot(0, false, "textures-far-large", 3);
        settle();
        auto after = shoot(0, false, "textures-far-small", 3);
        std::cout << "from 300 m: stone " << light.textureSize(stone) << ", " << double(bgfx::getStats()->gpuMemoryUsedByType[bgfx::MemoryType::Texture]) / 1e6 << " MB, difference " << differ(large, after) << "\n";
        CHECK(light.textureSize(stone) <= 128 && differ(large, after) < .2);
        light.textureQuality(textureQualities[normalTextures].size);
        bgfx::destroy(cpu);
        bgfx::destroy(fb);
        return;
    }
    CHECK(!full.stats.impostors && !levels.stats.impostors && flat.stats.impostors > 400);
    CHECK(levels.stats.triangles * 3 < full.stats.triangles && flat.stats.triangles * 10 < levels.stats.triangles);
    CHECK(flat.stats.draws < 80 && levels.stats.draws < 80); // Equal meshes share a draw.
    CHECK(a < 3 && b < 6);
    {
        // Plants: the same places as objects and as plants must give the same shapes. Then many more than a level can hold.
        auto keep = forest;
        auto& ground = *keep.objects[0].terrain;
        Level objects = keep, plants = keep;
        Object pattern = keep.objects[1];
        pattern.name = "Tree", pattern.model = "@tree", pattern.material.texture = "@bark", pattern.visible = false;
        pattern.transform = {{3, 40, 5}, {0, .4f, 0}, {1.1f, 1.3f, 1.1f}};
        Object top = pattern; // A child: a stone on top of the tree.
        top.name = "Top", top.model = "@rock", top.material.texture = "@stone", top.visible = true, top.parent = 1;
        top.transform = {{0, 6, 0}, {.3f, 0, 0}, {.5f, .5f, .5f}};
        objects.objects = plants.objects = {keep.objects[0], pattern, top};
        Terrain t = ground;
        t.kinds = {{1, 12, .7f, 1.4f, 2, 2000}};
        t.plant(0, 0, 0, 230, 2, 5);
        CHECK(t.plants.size() > 400 && t.plants.size() < 1000);
        plants.objects[0].terrain = std::make_shared<Terrain>(t);
        for (auto& p : t.plants) {
            Object o = pattern;
            o.visible = true, o.transform.position = {p.x, t.height(p.x, p.z), p.z};
            o.transform.rotation.y = pattern.transform.rotation.y + p.turn;
            o.transform.scale = {1.1f * p.size, 1.3f * p.size, 1.1f * p.size};
            objects.objects.push_back(o);
            if (objects.objects.size() < 512) {
                top.parent = int(objects.objects.size()) - 1;
                objects.objects.push_back(top);
            }
        }
        while (objects.objects.size() > 1024)
            objects.objects.pop_back();
        // As many plants as there are objects: those with a stone on top.
        size_t whole = 0;
        for (auto& o : objects.objects)
            whole += o.parent > 1;
        t.plants.resize(whole), objects.objects.resize(3 + 2 * whole);
        plants.objects[0].terrain = std::make_shared<Terrain>(t);
        light.show(Lighting::View::Normals);
        forest = objects, poses = forest.matrices();
        light.prepare(forest, jobs);
        auto one = shoot(1, true, "as-objects", 5);
        forest = plants, poses = forest.matrices();
        auto same = shoot(1, true, "as-plants", 5);
        std::cout << whole << " trees as objects and as plants: mean difference " << differ(one, same) << "\n";
        CHECK(same.stats.objects >= one.stats.objects && same.stats.objects <= one.stats.objects + 10 && differ(one, same) < .1 && differ(one, flat) > 1);
        light.show(Lighting::View::Shaded);
        // A forest with undergrowth.
        t.plants.clear();
        forest.objects[2].transform.position.y = .2f, forest.objects[2].transform.scale = {.2f, .3f, .2f}; // A stone at the foot.
        Object bush = pattern;
        bush.name = "Bush", bush.transform.scale = {.35f, .18f, .35f}, bush.cast = false;
        forest.objects.push_back(bush);
        t.kinds = {{1, 3.2f, .6f, 1.4f, .5f, 900}, {3, 1.1f, .6f, 1.4f, .6f, 90}};
        auto begin = std::chrono::steady_clock::now();
        auto trees = t.plant(0, 0, 0, 1000, 2, 1), bushes = t.plant(1, 0, 0, 1000, 1, 2);
        std::cout << "planted " << trees << " trees and " << bushes << " bushes in "
                  << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count() << " ms\n";
        CHECK(trees > 8000 && bushes > 50000);
        forest.objects[0].terrain = std::make_shared<Terrain>(t);
        poses = forest.matrices();
        auto many = shoot(1, true, "plants");
        checkOcclusion(many);
        CHECK(many.stats.objects > 8000 && many.stats.impostors > 4000 && many.stats.draws < 150 && !many.stats.dropped);
        if (!folder.empty()) {
            auto old = cam;
            cam.eye = {40, 120, -120}, cam.target = {20, 0, 0};
            shoot(1, true, "plants-above", 10);
            cam = old;
        }
        // Holes show the color of the empty background. Below the horizon there must be none.
        auto old = cam;
        cam.clear = 0xff00ffff, cam.eye = {0, 90, -230}, cam.target = {0, 0, -30};
        light.show(Lighting::View::Normals);
        auto down = shoot(1, true, "holes", 5);
        size_t holes = 0;
        for (size_t y = H * 3 / 8; y < H * 5 / 8; y++) // The middle, where the ground is behind every pixel.
            for (size_t i = (y * W + W / 4) * 4; i < (y * W + W * 3 / 4) * 4; i += 4)
                holes += down.pixels[i] > 200 && down.pixels[i + 1] < 60 && down.pixels[i + 2] > 200;
        std::cout << holes << " holes\n";
        CHECK(!holes);
        light.show(Lighting::View::Shaded);
        cam = old;
        forest = keep, poses = forest.matrices();
        light.prepare(forest, jobs);
    }
    light.setImage("@bark", paint([](int, int) { return Vec3{.9f, .1f, .1f}; }));
    auto autumn = shoot(1, true, "autumn", 5); // The impostors must follow the new texture.
    CHECK(autumn.stats.impostors == flat.stats.impostors && differ(autumn, flat) > 3);
    // An impostor has no maps for textures that its object does not have. White ones must look the same.
    light.setImage("@white", paint([](int, int) { return Vec3{1, 1, 1}; }));
    for (auto& o : forest.objects)
        o.material.emissive = {.1f, .2f, .3f};
    auto plain = shoot(1, true, "white-none", 8);
    CHECK(differ(autumn, plain) > 1);
    for (bool all : {false, true}) {
        for (auto& o : forest.objects)
            o.material.occlusion = o.material.surface = "@white", o.material.emission = all ? "@white" : "";
        auto white = shoot(1, true, all ? "white-all" : "white-surface", 8);
        CHECK(white.stats.impostors == plain.stats.impostors && differ(plain, white) < .01);
    }
    {
        // One tree on its way: mesh, then both without holes, then only the impostor.
        auto keep = forest;
        auto old = cam;
        size_t tree = impostorObjects.front();
        for (size_t i = 0; i < forest.objects.size(); i++)
            forest.objects[i].visible = i == tree;
        smooth = false; // FXAA mixes the background into the edge.
        cam.clear = 0xff00ffff, cam.target = forest.objects[tree].transform.position, cam.eye = cam.target, cam.eye.z -= 100;
        light.show(Lighting::View::Normals);
        shoot(1, true, "fade-size", 3);
        const float limit = 100 * light.detailOf(tree).size * H / 144; // Where the impostor is alone.
        auto at = [&](float larger, float detail, bool pictures, const char* file) {
            cam.eye.z = cam.target.z - limit / larger;
            return shoot(detail, pictures, file, 5);
        };
        auto close = at(1.2f, 1, true, "fade-near"), both = at(1.05f, 1, true, "fade-both"), mesh = at(1.05f, 1, false, "fade-mesh"), alone = at(1.05f, 1.2f, true, "fade-impostor"), away = at(.95f, 1, true, "fade-far");
        CHECK(!close.stats.impostors && close.stats.objects == 1 && away.stats.impostors == 1 && away.stats.triangles == 2);
        CHECK(both.stats.impostors == 1 && both.stats.objects == 1 && both.stats.triangles == mesh.stats.triangles + 2 && alone.stats.triangles == 2);
        auto empty = [&](const Shot& s, int x, int y) { auto* p = &s.pixels[(size_t(y) * W + x) * 4]; return p[0] > 200 && p[1] < 60 && p[2] > 200; };
        auto whole = [&](const Shot& a, const Shot& b, const Shot& mix) {
            size_t shown = 0, holes = 0;
            for (int y = 0; y < H; y++)
                for (int x = 0; x < W; x++)
                    if (!empty(a, x, y) && !empty(b, x, y))
                        shown++, holes += empty(mix, x, y);
            std::cout << "changing: " << shown << " pixels, " << holes << " holes, from the first " << differ(mix, a) << ", from the second " << differ(mix, b) << "\n";
            CHECK(shown > 100 && !holes && differ(mix, a) > 0 && differ(mix, b) > 0);
        };
        whole(mesh, alone, both);
        // The steps of a detail group: another mesh, then nothing.
        const float size = light.detailOf(tree).size;
        forest.objects[tree].details = {{DetailStep::Show::Mesh, size, 0, "@rock"}, {DetailStep::Show::Nothing, size / 4}};
        auto mixed = shoot(1, false, "fade-steps", 5);
        light.forceDetail(std::pair{tree, 0});
        auto first = shoot(1, false, "fade-first", 5);
        light.forceDetail(std::pair{tree, 1});
        auto second = shoot(1, false, "fade-second", 5);
        light.forceDetail({});
        whole(first, second, mixed);
        cam.eye.z = cam.target.z - (cam.target.z - cam.eye.z) * 4;
        auto leaving = shoot(1, false, "fade-leaving", 5);
        CHECK(mixed.stats.objects == 1 && leaving.stats.objects == 1 && leaving.stats.triangles > 0 && light.detailOf(tree).size < size / 3);
        light.show(Lighting::View::Shaded);
        smooth = true, forest = keep, cam = old;
    }
    if (!folder.empty()) {
        light.show(Lighting::View::Normals);
        shoot(0, true, "normals-full", 3), shoot(1, true, "normals-impostors", 3);
        light.show(Lighting::View::Shaded);
        cam.eye = {40, 120, -120}, cam.target = {20, 0, 0};
        shoot(0, true, "above-full", 3), shoot(1, true, "above-impostors", 3);
    }
    bgfx::destroy(cpu);
    bgfx::destroy(fb);
}
} // namespace
int main(int argc, char** argv) {
    if (argc < 3 || argc > 5)
        return 1;
    HWND hwnd = CreateWindowW(L"STATIC", L"Engine detail test", WS_OVERLAPPEDWINDOW, 0, 0, 320, 240, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!hwnd)
        return 2;
    std::string api = argv[1];
    auto type = api == "vk" ? bgfx::RendererType::Vulkan : api == "gl" ? bgfx::RendererType::OpenGL : bgfx::RendererType::Direct3D11;
    bgfx::renderFrame();
    bgfx::Init init;
    init.type = type;
    init.swapChain.nwh = hwnd;
    init.swapChain.width = 320;
    init.swapChain.height = 240;
    if (!bgfx::init(init))
        return 3;
    int result = 0;
    try {
        CHECK(bgfx::getRendererType() == type);
        exercise(argv[2], api, argc >= 4 ? argv[3] : "", argc == 5 ? argv[4] : "");
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        result = 4;
    }
    bgfx::shutdown();
    DestroyWindow(hwnd);
    return result;
}
