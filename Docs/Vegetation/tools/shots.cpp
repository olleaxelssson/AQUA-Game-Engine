// Pictures and times of Projects/Vegetation, for both engines: fields that the old one lacks are skipped.
// shots <api> <shaders> <Projects/Vegetation> <comparison levels> <out> <shots|walk|bench|counts|motion|check> <views, or all> <sets, such as ABCD> [w h] [switches]
// A: the older plants and drawing. B: new plants, older drawing. C: older plants, new drawing. D: both. A and B belong to the old engine.
// E: fewer opaque blades. F: masked cards and blades. G/H/I: D/E/F with 15 grass types.
// Run VegetationBench variants <copy of Projects/Vegetation> first.
// switches: names of single things to turn off in D, with commas: lively, exact, thin, soak, natural, contact, wind, cover, adapt.
#define _CRT_SECURE_NO_WARNINGS
#include "window.hpp"
#include <engine/component.hpp>
#include <engine/math.hpp>
#include <engine/terrain.hpp>
#include <thread>
using Clock = std::chrono::steady_clock;
static double ms(Clock::time_point from) { return std::chrono::duration<double, std::milli>(Clock::now() - from).count(); }
struct View {
    std::string name, level;
    Camera cam;
    Air air;
    Vec3 sun{};             // 0: that of the level.
    float strong = 1;       // Times the sunlight of the level.
    Color sunColor{0, 0, 0}; // The same.
    Vec3 step{0, 0, .03f}; // For each picture of a walk.
    size_t plants = 200000;
};
template <class L> void change(L& l, char set, const std::string& off) {
    auto is = [&](const char* name) { return ("," + off + ",").find("," + std::string(name) + ",") == std::string::npos; };
    const bool draw = set >= 'C' && set <= 'I';
    if constexpr (requires { l.look.lively; }) {
        l.look.lively = draw && is("lively"), l.look.exact = draw && is("exact"), l.look.fogShade = draw;
        for (auto& o : l.objects) {
            if (set == 'C' && o.material.scatter > 0)
                o.material.thin = .6f, o.material.scatter = 0;
            if (!is("thin"))
                o.material.thin = 0;
            if (!is("soak"))
                o.material.soak = 0;
            if (o.terrain && !is("cover")) {
                auto t = std::make_shared<Terrain>(*o.terrain);
                for (auto& k : t->kinds)
                    k.density = 0;
                o.terrain = t;
            }
        }
    }
    if (!is("natural"))
        l.look.natural = 0;
    if (!is("contact"))
        l.look.contact = 0;
    if (!is("adapt"))
        l.look.adapt = 0;
}
static std::string suffix(char set) {
    if (set >= 'G' && set <= 'I')
        return " - 15" + (set == 'G' ? std::string(" Current") : suffix(char(set - 3)));
    return set == 'E' ? " - Geometry" : set == 'F' ? " - Hybrid" : "";
}
static bool tuft(const Object& o) {
    return o.name == "reed" || o.name.ends_with(" grass");
}
static void variant(Object& o, const fs::path& home, char set, const std::string& step) {
    auto model = [&](std::string part) {
        auto file = home / "Assets/Models" / (o.name + part + ".glb");
        CHECK(fs::is_regular_file(file));
        return file.string() + "#mesh0.0";
    };
    if (set != 'E')
        o.model = model(suffix(set));
    if (set == 'F') {
        o.material.texture = (home / "Assets/Textures/tuft-color.png").string();
        o.material.normal = (home / "Assets/Textures/tuft-normal.png").string();
        o.material.cutout = .5f;
    }
    if (!step.empty()) { // Inspect a single detail mesh at a fixed distance in the plant library.
        o.model = model(suffix(set) + step);
        o.details.clear();
        return;
    }
    CHECK(o.details.size() == (o.name == "reed" ? 1u : 2u));
    o.details.back().model = model(suffix(set) + " far");
    if (o.details.size() == 2)
        o.details.front().model = model(suffix(set) + " middle");
}
// Split each existing rule's density budget. Keep the terrain, trees, distance and wind.
static void diversify(Level& level, const fs::path& home) {
    auto t = std::make_shared<Terrain>(*level.objects.at(0).terrain);
    const auto original = t->kinds.size();
    int total = 0;
    for (size_t i = 0; i < original; i++) {
        const auto rule = t->kinds[i];
        auto source = level.objects.at(rule.object);
        if (!source.name.ends_with(" grass"))
            continue;
        total++;
        auto add = [&](std::string stage, float fraction, unsigned seed) {
            auto o = source;
            o.name = stage + " " + source.name;
            variant(o, home, 'D', "");
            auto k = rule;
            k.seed += seed;
            k.density *= fraction;
            t->kinds[i].density -= k.density;
            if (stage == "dry")
                k.shade = -.95f, k.clump = 4, k.gather = .8f;
            if (stage == "trampled")
                k.layers = {.15f, .05f, 1, .02f}, k.clump = 1.4f, k.gather = .35f;
            k.object = int(level.objects.size());
            level.objects.push_back(std::move(o));
            t->kinds.push_back(k);
            total++;
        };
        add("young", .19f, 101);
        add("old", .15f, 211);
        if (source.name == "clover grass")
            add("trampled", .11f, 307);
        else if (source.name != "verge grass")
            add("dry", .095f, 401);
    }
    CHECK(total == 15);
    t->validate();
    level.objects[0].terrain = t;
}
static void variants(fs::path home) {
    home = fs::absolute(home);
    for (std::string name : {"Woodland trail", "Wetland road"})
        for (char set : {'E', 'F', 'G', 'H', 'I'}) {
            auto level = Level::load(home / "Levels" / (name + ".level"));
            if (set >= 'G')
                diversify(level, home);
            const char style = set >= 'G' ? char(set - 3) : set;
            int count = 0;
            for (auto& o : level.objects)
                if (tuft(o))
                    variant(o, home, style, ""), count++;
            CHECK(count == (set >= 'G' ? 15 : 4) + (name == "Wetland road"));
            const auto path = home / "Levels" / (name + suffix(set) + ".level");
            level.save(path);
            auto copy = Level::load(path);
            CHECK(copy.objects.size() == level.objects.size());
            CHECK(copy.objects[0].terrain->kinds.size() == level.objects[0].terrain->kinds.size());
            for (size_t i = 0; i < copy.objects.size(); i++) {
                auto &a = level.objects[i], &b = copy.objects[i];
                if (!tuft(a))
                    continue;
                CHECK(a.material.cutout == b.material.cutout && a.details.size() == b.details.size());
                CHECK(fs::path(a.model) == fs::path(b.model) && fs::path(a.material.texture) == fs::path(b.material.texture));
                for (size_t j = 0; j < a.details.size(); j++)
                    CHECK(fs::path(a.details[j].model) == fs::path(b.details[j].model));
            }
            print("Saved", path);
        }
}
#include "grass-check.hpp"
int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "variants") {
        try { variants(argv[2]); return 0; }
        catch (const std::exception& e) { return std::cerr << e.what() << '\n', 1; }
    }
    if (argc < 9)
        return 1;
    const std::string api = argv[1], mode = argv[6], only = argv[7], sets = argv[8], off = argc > 11 ? argv[11] : "";
    const fs::path home = argv[3], other = argv[4], out = argv[5];
    const int w = argc > 10 ? std::stoi(argv[9]) : 1280, h = argc > 10 ? std::stoi(argv[10]) : 720;
    fs::create_directories(out);
    return withGraphics(api, [&] {
        Jobs jobs{};
        Target dst{uint16_t(w), uint16_t(h)};
        if (mode == "check") {
            for (char set : sets) {
                CHECK(set >= 'G' && set <= 'I');
                Lighting light(argv[2]);
                checkGrass(home, out, light, jobs, dst, set);
            }
            return;
        }
        const Air fair{.clouds = 0, .seconds = 5, .breeze = 4}, gray{.clouds = 1, .seconds = 5, .breeze = 3}, after{.clouds = .5f, .wet = 1, .seconds = 5, .breeze = 9}, storm{.clouds = .7f, .seconds = 5, .breeze = 16};
        const std::string f = "Woodland trail", s = "Wetland road", p = "Plant library";
        const Vec3 noon{.18f, .95f, .22f}, sunset{.55f, .13f, .62f}, side{-.9f, .22f, .1f};
        const std::vector<View> views{
            {"middle", p, {.eye = {-1.85f, .52f, -20.35f}, .target = {-1.85f, .4f, -18}, .fov = 29}, fair},
            {"far", p, {.eye = {-1.85f, .52f, -20.35f}, .target = {-1.85f, .4f, -18}, .fov = 29}, fair},
            {"reed", p, {.eye = {2.775f, 1, -21.2f}, .target = {2.775f, 1, -18}, .fov = 42}, fair},
            {"trail", f, {.eye = {-1.55f, 1.7f, -14}, .target = {.1f, 1.25f, 0}, .fov = 62}, fair},
            {"trailLow", f, {.eye = {-1.6f, .55f, -11}, .target = {-.9f, .55f, 0}, .fov = 60}, fair},
            {"edge", f, {.eye = {-.6f, 1.7f, 0}, .target = {1.9f, 1.2f, 16}, .fov = 62}, fair},
            {"meadow", f, {.eye = {1.6f, 1.7f, 12}, .target = {3.4f, .9f, 26}, .fov = 60}, fair},
            {"meadowLow", f, {.eye = {1.2f, .45f, 12}, .target = {4.4f, .5f, 24}, .fov = 55}, fair},
            {"feet", f, {.eye = {-3.2f, 4.2f, 13.2f}, .target = {-2.2f, .3f, 15.4f}, .fov = 50}, fair},
            {"back", f, {.eye = {1.9f, 1.7f, 22}, .target = {.4f, 2.2f, 2}, .fov = 62}, fair},
            {"noon", f, {.eye = {-1.55f, 1.7f, -14}, .target = {.1f, 1.25f, 0}, .fov = 62}, fair, noon},
            {"overcast", f, {.eye = {-1.55f, 1.7f, -14}, .target = {.1f, 1.25f, 0}, .fov = 62}, gray, {}, .15f},
            {"rainwind", f, {.eye = {-.6f, 1.7f, 0}, .target = {1.9f, 1.2f, 16}, .fov = 62}, after, side},
            {"crown", f, {.eye = {-1.2f, 1.6f, -8}, .target = {2.6f, 6.5f, -1}, .fov = 60}, fair},
            {"fern", f, {.eye = {-2.2f, .9f, -10}, .target = {-4.2f, .2f, -7.4f}, .fov = 50}, fair},
            {"wet", s, {.eye = {-1.9f, 1.75f, -10}, .target = {-.6f, 1.2f, 4}, .fov = 62}, fair},
            {"wetLow", s, {.eye = {-1.6f, .75f, -6.5f}, .target = {1.6f, .4f, 3}, .fov = 58}, fair},
            {"road", s, {.eye = {-7.4f, 2.4f, -14}, .target = {-5.2f, 1.5f, 6}, .fov = 60}, fair},
            {"sunset", s, {.eye = {-1.9f, 1.75f, -10}, .target = {4.6f, 1.5f, 4}, .fov = 62}, {.clouds = .3f, .seconds = 5, .breeze = 2}, sunset, .6f, {1, .52f, .26f}},
            {"trees", p, {.eye = {-3, 5.5f, -30}, .target = {-3, 5.2f, 0}, .fov = 40}, fair},
            {"low", p, {.eye = {.2f, 2.0f, -21.5f}, .target = {.2f, .55f, -12}, .fov = 42}, fair},
            {"grasses", p, {.eye = {.15f, .8f, -22.6f}, .target = {.15f, .62f, -18}, .fov = 40}, fair}};
        // The forest of the engine, with few and with many plants: walk390 and walk10k. FOREST is its level.
        const Camera walk{.eye = {0, 2, -3}, .target = {0, 2, 20}, .farPlane = 900};
        auto all = views;
        for (auto [name, plants] : {std::pair{"walk390", 390}, {"walk10k", 10000}})
            all.push_back({.name = name, .level = "", .cam = walk, .air = {}, .step = {0, 0, .06f}, .plants = size_t(plants)});
        for (auto& v : all)
            for (char set : sets) {
                if (only != "all" && ("," + only + ",").find("," + v.name + ",") == std::string::npos)
                    continue;
                Lighting light(argv[2]); // Each trial starts without foot marks or temporal history from the last.
                const bool plants = set >= 'D' || v.level == p;
                const auto began = Clock::now();
                auto base = Level::load(v.level.empty() ? fs::path(std::getenv("FOREST")) : (plants ? home / "Levels" : other) / (v.level + (v.level == p ? "" : plants ? suffix(set) : set == 'B' ? " - art" : " - before") + ".level"));
                if (v.name == "middle" || v.name == "far" || v.name == "reed")
                    for (auto& o : base.objects)
                        if (tuft(o) && (v.name == "reed" || o.name != "reed"))
                            variant(o, fs::absolute(home), set >= 'G' ? char(set - 3) : set, v.name == "middle" ? " middle" : " far");
                if (v.level.empty())
                    base.look.natural = 32;
                change(base, set, off);
                if (v.sun.y > 0)
                    base.sun = v.sun;
                base.sunlight *= v.strong;
                if (v.sunColor.r > 0)
                    base.sunColor = v.sunColor;
                light.plantLimit(v.plants), light.prepare(base, jobs);
                if (const char* part = std::getenv("GRASS")) // Percent, as the setting of a game.
                    light.grass({.density = std::atoi(part)}, 0, false);
                const double loaded = ms(began);
                const auto poses = base.matrices();
                auto l = base;
                auto air = v.air;
                if (off.find("wind") != std::string::npos)
                    air.breeze = 0;
                auto frame = [&](const Camera& cam, GeometrySample* sample = nullptr) {
                    setAir(l, base, air), light.air(air), light.sky(l, jobs), light.poll(), light.lamps(lamps(l, poses));
                    light.render(l, poses, cam, uint16_t(w), uint16_t(h), l.look, 0, dst.buffer.idx, 0, 0, sample);
                };
                auto save = [&](const std::string& name) {
                    Image image{w, h, dst.read()};
                    if (bgfx::getCaps()->originBottomLeft)
                        for (int y = 0; y < h / 2; y++)
                            std::swap_ranges(image.pixels.begin() + y * w * 4, image.pixels.begin() + (y + 1) * w * 4, image.pixels.end() - (y + 1) * w * 4);
                    for (size_t i = 3; i < image.pixels.size(); i += 4)
                        image.pixels[i] = 255;
                    savePng(image, out / (name + ".png"));
                };
                light.cut();
                int warm = 0;
                for (const auto t = Clock::now(); ms(t) < (v.level == p ? 1500 : 4500) || warm % 8; ++warm)
                    frame(v.cam), bgfx::frame();
                const std::string name = v.name + "-" + set;
                if (mode == "counts") {
                    // bgfx numPrims misses indirect instances. Read their counts outside the timed walks.
                    GeometrySample sample;
                    frame(v.cam, &sample);
                    std::array<uint32_t, 384> counts{};
                    CHECK(sample.lists <= counts.size());
                    if (sample.lists) {
                        const auto ready = bgfx::read(bgfx::BufferRegion{.handle = bgfx::DynamicIndexBufferHandle{sample.counts}, .size = uint32_t(sample.lists * sizeof(uint32_t))}, counts.data());
                        while (bgfx::frame() < ready) {}
                    } else
                        bgfx::frame();
                    uint64_t triangles = sample.color.triangles;
                    for (auto draw : sample.indirect)
                        if (draw.pass == 0) {
                            CHECK(draw.list < sample.lists && counts[draw.list] <= draw.room);
                            triangles += uint64_t(counts[draw.list]) * draw.triangles;
                        }
                    print("COLOR", name, triangles, "direct", sample.color.triangles, "lists", sample.lists);
                    continue;
                }
                if (mode == "motion") {
                    // Settle temporal history at the same point in the eight-frame jitter cycle.
                    light.cut();
                    for (int i = 0; i < 48; i++)
                        frame(v.cam), bgfx::frame();
                    for (int i = 0; i < 240; i++) {
                        air.seconds += 1 / 60., air.carried += air.breeze / 60;
                        if (v.name == "feet" && i >= 30 && i < 180 && off.find("contactgrass") == std::string::npos) {
                            const float x = .5f - (i - 30) / 30.f, z = 14 - x * .6f;
                            light.push({{x, base.objects[0].terrain->height(x, z), z, .45f}});
                        }
                        if (i == 180)
                            light.push({});
                        auto cam = v.cam;
                        if (v.name != "feet")
                            cam.eye = cam.eye + v.step * float(i), cam.target = cam.target + v.step * float(i);
                        frame(cam);
                        if (i % 3 == 0)
                            save(name + "-" + std::to_string(100 + i / 3));
                        else
                            bgfx::frame();
                    }
                    print("MOTION", name);
                    continue;
                }
                if (mode == "shots") {
                    light.cut();
                    if (v.name == "feet" && ("," + off + ",").find(",contactgrass,") == std::string::npos) // Somebody walks from the trail into the grass.
                        for (float x = .5f; x > -4.5f; x -= .08f)
                            light.push({{x, base.objects[0].terrain->height(x, 14 - x * .6f), 14 - x * .6f, .45f}}), air.seconds += 1 / 60., frame(v.cam), bgfx::frame();
                    for (int i = 0; i < 48; i++)
                        frame(v.cam), i < 47 ? void(bgfx::frame()) : void();
                    save(name), print(name);
                    continue;
                }
                std::vector<double> gpu, cpu, whole;
                std::map<std::string, double> passes; // With PASSES in the environment: the time of each pass. It costs some time itself.
                if (std::getenv("PASSES"))
                    bgfx::setDebug(BGFX_DEBUG_PROFILER);
                for (int i = 0; i < 360; i++) {
                    auto cam = v.cam;
                    if (mode == "walk")
                        cam.eye = cam.eye + v.step * float(i), cam.target = cam.target + v.step * float(i);
                    air.seconds += 1 / 60., air.carried += air.breeze / 60;
                    if (mode == "walk")
                        light.push({{cam.eye.x, cam.eye.y - 1.7f, cam.eye.z, .45f}});
                    const auto t = Clock::now();
                    frame(cam), cpu.push_back(ms(t));
                    if (mode == "walk" && w <= 960 && i % 4 == 0 && i < 240)
                        save(name + "-" + std::to_string(100 + i / 4)), whole.push_back(0);
                    else
                        bgfx::frame(), whole.push_back(ms(t));
                    auto* st = bgfx::getStats();
                    for (int k = 0; std::getenv("PASSES") && k < st->numViewStats; k++)
                        passes[st->viewStats[k].name] += double(st->viewStats[k].gpuTimeEnd - st->viewStats[k].gpuTimeBegin) * 1000 / double(st->gpuTimerFreq) / 360;
                    gpu.push_back(double(st->gpuTimeEnd - st->gpuTimeBegin) * 1000 / double(st->gpuTimerFreq));
                }
                for (auto& [pass, time] : passes)
                    print("PASS", name, off.empty() ? "-" : off, time, pass);
                auto at = [](std::vector<double> x, double part) { std::ranges::sort(x); return x[size_t(double(x.size() - 1) * part)]; };
                if constexpr (requires { light.coverStats(); }) {
                    const auto c = light.coverStats();
                    print("COVER", name, c.plants, "plants", c.tiles, "tiles", c.made, "made", c.growMs, "ms grow", c.joinMs, "ms join", double(c.bytes) / 1e6, "MB");
                }
                print("DRAWS", name, bgfx::getStats()->numDraw, "triangles", bgfx::getStats()->numPrims[bgfx::Topology::TriList]);
                print("TIME", api, w, h, mode, name, off.empty() ? "-" : off, "gpu", at(gpu, .5), "p95", at(gpu, .95), "cpu", at(cpu, .5), "frame", at(whole, .5), "p95", at(whole, .95), "worst", at(whole, 1), "load", loaded, "MB", double(bgfx::getStats()->gpuMemoryUsed) / 1e6);
            }
    });
}
