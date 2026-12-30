// Pictures and times of Projects/Surfaces, for both engines: fields that the old one lacks are skipped.
// shots <api> <shaders> <Projects/Surfaces> <out> <shots|walk|bench|dark> <views, or all> <sets, such as ABCD> [w h] [switches]
// A: old materials and drawing. B: new textures in the channels that were there. C: old textures, new drawing. D: both.
// switches: names of single things to turn off in D, with commas: exact, fogshade, soak, layermaps, normals. adapt: also the exposure that follows the scene.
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
    Vec3 step{0, 0, .03f}; // For each picture of a walk.
    size_t plants = 200000;
};
template <class L> void change(L& l, bool draw, const std::string& off) {
    auto is = [&](const char* name) { return draw && ("," + off + ",").find("," + std::string(name) + ",") == std::string::npos; };
    if constexpr (requires { l.look.exact; }) {
        l.look.exact = is("exact"), l.look.fogShade = is("fogshade");
        for (auto& o : l.objects) {
            if (!is("soak"))
                o.material.soak = 0;
            else if (!o.material.soak && !o.material.scatter && !o.material.emissive.r)
                o.material.soak = .4f;
            if (off.find("normals") != std::string::npos)
                o.material.normal.clear();
            if (o.terrain && !is("layermaps")) {
                auto t = std::make_shared<Terrain>(*o.terrain);
                for (auto& layer : t->layers)
                    layer.normal.clear(), layer.surface.clear();
                o.terrain = t;
            }
        }
    }
}
int main(int argc, char** argv) {
    if (argc < 8)
        return 1;
    const std::string api = argv[1], mode = argv[5], only = argv[6], sets = argv[7], off = argc > 10 ? argv[10] : "";
    const fs::path home = argv[3], out = argv[4];
    const int w = argc > 9 ? std::stoi(argv[8]) : 1280, h = argc > 9 ? std::stoi(argv[9]) : 720;
    fs::create_directories(out);
    return withGraphics(api, [&] {
        Lighting light(argv[2]);
        Jobs jobs{};
        Target dst{uint16_t(w), uint16_t(h)};
        const Air dry{.clouds = .15f, .seconds = 5}, rain{.rain = .75f, .clouds = .95f, .wet = 1, .seconds = 5}, damp{.clouds = .5f, .wet = .35f, .seconds = 5}, evening{.clouds = .3f, .seconds = 5}, after{.clouds = .6f, .wet = 1, .seconds = 5};
        const std::string f = "Forest path", s = "Wet street";
        const std::vector<View> views{
            {"path", f, {.eye = {.1f, 1.65f, -4}, .target = {.4f, .9f, 6}, .fov = 60}, dry},
            {"ground", f, {.eye = {.5f, .95f, -1.2f}, .target = {1.9f, .1f, 1.1f}, .fov = 50}, dry},
            {"roots", f, {.eye = {-.3f, 1.1f, -.5f}, .target = {-2.3f, .2f, 1.5f}, .fov = 50}, dry},
            {"boards", f, {.eye = {.75f, 1.25f, 4}, .target = {1.4f, .2f, 7.5f}, .fov = 52}, dry},
            {"sun", f, {.eye = {.9f, 1.5f, 5}, .target = {-8, 3.2f, 9.5f}, .fov = 62}, dry},
            {"boardsRain", f, {.eye = {.75f, 1.25f, 4}, .target = {1.4f, .2f, 7.5f}, .fov = 52}, rain},
            {"groundRain", f, {.eye = {.5f, .95f, -1.2f}, .target = {1.9f, .1f, 1.1f}, .fov = 50}, rain},
            {"pathRain", f, {.eye = {.1f, 1.65f, -4}, .target = {.4f, .9f, 6}, .fov = 60}, rain},
            {"shelter", f, {.eye = {-2.2f, 1.6f, -8.5f}, .target = {-4, 1.3f, -13}, .fov = 55}, rain},
            {"street", s, {.eye = {-.4f, 1.65f, -7}, .target = {-.3f, 1.35f, 4}, .fov = 62}, after},
            {"streetDry", s, {.eye = {-.4f, 1.65f, -7}, .target = {-.3f, 1.35f, 4}, .fov = 62}, evening},
            {"streetRain", s, {.eye = {-.4f, 1.65f, -7}, .target = {-.3f, 1.35f, 4}, .fov = 62}, rain},
            {"streetDamp", s, {.eye = {-.4f, 1.65f, -7}, .target = {-.3f, 1.35f, 4}, .fov = 62}, damp},
            {"door", s, {.eye = {-1.2f, 1.6f, -2.6f}, .target = {2.4f, 1.1f, .6f}, .fov = 58}, after},
            {"sign", s, {.eye = {1.2f, 1.5f, -.6f}, .target = {-2.4f, 1.3f, 2.4f}, .fov = 58}, after}};
        // The forest of the engine, with few and with many plants: walk390 and walk10k. FOREST is its level.
        const Camera walk{.eye = {0, 2, -3}, .target = {0, 2, 20}, .farPlane = 900};
        auto all = views;
        for (auto [name, plants] : {std::pair{"walk390", 390}, {"walk10k", 10000}})
            all.push_back({.name = name, .level = "", .cam = walk, .air = {}, .step = {0, 0, .06f}, .plants = size_t(plants)});
        for (auto& v : all)
            for (char set : sets) {
                if (only != "all" && ("," + only + ",").find("," + v.name + ",") == std::string::npos)
                    continue;
                const bool textures = set == 'B' || set == 'D', draw = set == 'C' || set == 'D';
                const auto began = Clock::now();
                auto base = Level::load(v.level.empty() ? fs::path(std::getenv("FOREST")) : home / "Levels" / (v.level + (textures ? "" : " - before") + ".level"));
                if (v.level.empty())
                    base.look.natural = 32;
                change(base, draw, off);
                if (off.find("adapt") != std::string::npos)
                    base.look.adapt = 0;
                light.plantLimit(v.plants), light.prepare(base, jobs);
                const double loaded = ms(began);
                const auto poses = base.matrices();
                auto l = base;
                auto air = v.air;
                auto frame = [&](const Camera& cam) {
                    setAir(l, base, air), light.air(air), light.sky(l, jobs), light.poll(), light.lamps(lamps(l, poses));
                    light.render(l, poses, cam, uint16_t(w), uint16_t(h), l.look, 0, dst.buffer.idx);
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
                for (const auto t = Clock::now(); ms(t) < 4500;) // The light of the room comes in jobs that tell nothing.
                    frame(v.cam), bgfx::frame();
                const std::string name = v.name + "-" + set;
                if (mode == "shots") {
                    light.cut();
                    for (int i = 0; i < 48; i++)
                        frame(v.cam), i < 47 ? void(bgfx::frame()) : void();
                    save(name), print(name);
                    continue;
                }
                if (mode == "dark") { // The sign goes out: a picture before, and some after it.
                    save(name + "-000");
                    for (auto* some : {&base, &l})
                        for (auto& o : some->objects)
                            if (o.name.starts_with("Sign") || o.name == "Light of the sign")
                                o.material.emissive = Color{0, 0, 0}, o.components.clear();
                    for (int i = 1; i <= 240; i++) {
                        std::this_thread::sleep_for(std::chrono::milliseconds(12));
                        frame(v.cam);
                        if (i == 1 || i == 6 || i == 30 || i == 60 || i == 120 || i == 240)
                            save(name + "-" + std::to_string(1000 + i).substr(1));
                        else
                            bgfx::frame();
                    }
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
                    air.seconds += 1 / 60.;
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
                print("TIME", api, w, h, mode, name, off.empty() ? "-" : off, "gpu", at(gpu, .5), "p95", at(gpu, .95), "cpu", at(cpu, .5), "frame", at(whole, .5), "p95", at(whole, .95), "worst", at(whole, 1), "load", loaded, "MB", double(bgfx::getStats()->gpuMemoryUsed) / 1e6);
            }
    });
}
