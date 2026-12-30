// Pictures and times for the lighting report. One source for the engine before and after: fields that the old one lacks are skipped.
// study <api> <runtime folder> <out folder> <meters of natural light> <shots|bench|walk> [filter] [w h]
#include "window.hpp"
#include <engine/bounce.hpp>
#include <engine/terrain.hpp>
#include <engine/math.hpp>
#include <thread>
using Clock = std::chrono::steady_clock;
template <class P> void natural(P& post, float meters) {
    if constexpr (requires { post.natural; })
        post.natural = meters;
}
static double ms(Clock::time_point from) { return std::chrono::duration<double, std::milli>(Clock::now() - from).count(); }
static Object& put(Level& l, Vec3 pos, Vec3 size, Color c, float rough = .78f) {
    auto& o = l.objects.emplace_back(thing("Box", pos, size));
    o.material.color = c, o.material.roughness = rough, o.material.metallic = 0;
    return o;
}
static Level walkway(bool rooms, bool mirror) {
    Level l;
    l.lights.clear(), l.sun = {-1, .61f, -.5f}, l.sunColor = {1, .76f, .5f}, l.sunlight = 5, l.look.contact = .5f, l.ambient = .5f;
    const Color plaster{.6f, .54f, .45f}, tile{.23f, .27f, .29f}, red{.54f, .065f, .018f};
    put(l, {0, -.2f, 0}, {25, .4f, 18}, tile, .32f), put(l, {0, 3.8f, 0}, {8, .4f, 14}, plaster), put(l, {4.2f, 1.8f, 0}, {.4f, 3.6f, 14}, red);
    put(l, {0, 1.8f, 7.2f}, {9, 3.6f, .4f}, plaster), put(l, {0, 1.8f, -7.2f}, {9, 3.6f, .4f}, plaster);
    for (int z = -6; z <= 6; z += 3) {
        put(l, {-3.68f, 1.8f, float(z)}, {.64f, 3.6f, .54f}, plaster), put(l, {-3.68f, .12f, float(z)}, {.8f, .24f, .72f}, plaster);
        put(l, {-3.68f, 3.4f, float(z)}, {.8f, .4f, .72f}, plaster), put(l, {0, 3.45f, float(z)}, {8, .3f, .32f}, plaster);
    }
    for (int z = -1; z <= 5; z += 3) {
        put(l, {1.6f, .4f, float(z)}, {1.25f, .8f, 1.25f}, plaster);
        put(l, {1.6f, 1.35f, float(z)}, {1.1f, 1.1f, 1.1f}, {.65f, .62f, .6f}, z == 2 ? .18f : .7f).model = "@sphere";
    }
    if (rooms) {
        auto& o = put(l, {0, 1.8f, 0}, {8, 3.6f, 14}, plaster);
        o.model.clear(), o.components = {{"RoomLight", {{"spacing", .65f}, {"reflections", mirror ? 1.f : 0.f}}}};
    }
    return l;
}
// A street at night: wet road, houses, a lit doorway, lamps and a bright sign beside a matte wall.
static Level street() {
    Level l;
    l.lights.clear(), l.sunlight = 0, l.sun = {.3f, .8f, .2f}, l.zenith = {.006f, .009f, .02f}, l.horizon = {.018f, .02f, .035f}, l.ground = {.006f, .006f, .008f}, l.ambient = 1;
    const Color wall{.42f, .36f, .3f}, road{.035f, .037f, .042f};
    put(l, {0, -.2f, 0}, {40, .4f, 40}, road, .12f);
    put(l, {-6, 3, 0}, {4, 6, 24}, wall), put(l, {6, 3, 5}, {4, 6, 14}, wall), put(l, {0, 3, 16}, {16, 6, 1}, wall);
    put(l, {6, 3, -9}, {4, 6, 6}, wall), put(l, {6, 4.4f, -4}, {4, 3.2f, 4}, wall), put(l, {7.8f, 1.4f, -4}, {.4f, 2.8f, 4}, {.7f, .6f, .4f}), put(l, {6, .02f, -4}, {4, .04f, 4}, wall);
    put(l, {-3.9f, 2.6f, 2}, {.12f, 1, 3}, {.1f, .1f, .1f}).material.emissive = {6, .5f, 1.6f};
    for (float z : {-6.f, 0.f, 6.f})
        put(l, {2.5f, 1, z}, {.7f, 2, .7f}, {.7f, .7f, .72f}, z < 0 ? .08f : z > 0 ? .8f : .35f).model = "@sphere";
    l.lights.push_back({.type = Light::Type::Point, .position = {6, 2.4f, -4}, .color = {1, .72f, .4f}, .intensity = 9, .range = 9});
    l.lights.push_back({.type = Light::Type::Point, .position = {-3, 4.6f, -5}, .color = {1, .8f, .55f}, .intensity = 14, .range = 14});
    return l;
}
// The same light on gray things: opposite sides, and spheres from smooth to rough.
static Level gray() {
    Level l;
    l.lights.clear();
    put(l, {0, -.2f, 0}, {60, .4f, 60}, {.35f, .35f, .35f}, .9f);
    for (int i = 0; i < 6; i++)
        put(l, {i * 1.5f - 3.75f, .75f, 1.5f}, {1.2f, 1.2f, 1.2f}, {.6f, .6f, .6f}, .05f + .18f * i).model = "@sphere", l.objects.back().material.metallic = 1;
    for (int i = 0; i < 3; i++)
        put(l, {i * 2.5f - 2.5f, .6f, -1}, {1.2f, 1.2f, 1.2f}, {.5f, .5f, .5f}, .9f).transform.rotation = {0, 45, 0};
    return l;
}
int main(int argc, char** argv) {
    if (argc < 6)
        return 1;
    const std::string api = argv[1], mode = argv[5], only = argc > 6 ? argv[6] : "";
    const fs::path root = argv[2], out = argv[3];
    const float meters = std::stof(argv[4]);
    const int w = argc > 8 ? std::stoi(argv[7]) : 1280, h = argc > 8 ? std::stoi(argv[8]) : 720;
    fs::create_directories(out);
    return withGraphics(api, [&] {
        Lighting light(root / "shaders");
        Jobs jobs{};
        Target dst{uint16_t(w), uint16_t(h)};
        auto forest = Level::load("D:/Github/Engine/build/lighting/work/Runtime/assets/Forest.level");
        natural(forest.look, meters);
        struct View {
            std::string name;
            Level level;
            Camera cam;
            size_t plants;
        };
        std::vector<View> views;
        const Camera walk{.eye = {0, 2, -3}, .target = {0, 2, 20}, .farPlane = 900}, ridge{.eye = {0, 7, -13}, .target = {0, 3, 25}, .farPlane = 900};
        views.push_back({"walk390", forest, walk, 390}), views.push_back({"walk10k", forest, walk, 10000}), views.push_back({"ridge390", forest, ridge, 390}), views.push_back({"ridge10k", forest, ridge, 10000});
        views.push_back({"under10k", forest, {.eye = {14, 2.4f, 8}, .target = {30, 2, 22}, .farPlane = 900}, 10000});
        auto cloudy = forest;
        cloudy.sunlight = .3f;
        views.push_back({"overcast10k", cloudy, walk, 10000});
        const Camera inside{.eye = {-.8f, 1.66f, -5.7f}, .target = {.4f, 1.43f, 2}, .fov = 62};
        views.push_back({"walkwayOff", walkway(false, false), inside, 0}), views.push_back({"walkwayRoom", walkway(true, true), inside, 0}), views.push_back({"walkwayNoMirror", walkway(true, false), inside, 0});
        auto night = street();
        natural(night.look, meters);
        views.push_back({"street", night, {.eye = {-1, 1.7f, -13}, .target = {.6f, 1.5f, 2}, .fov = 62}, 0});
        night.look.mirrors = 1, night.look.ssao = true;
        views.push_back({"streetMirrors", night, {.eye = {-1, 1.7f, -13}, .target = {.6f, 1.5f, 2}, .fov = 62}, 0});
        views.push_back({"streetTurned", night, {.eye = {-1, 1.7f, -9}, .target = {-1.4f, .4f, 2}, .fov = 62}, 0}); // The doorway is outside of the picture.
        struct Sky { const char* name; Vec3 sun; Color color; float light; Color zenith, horizon; };
        for (auto& s : {Sky{"grayNoon", {.2f, 1, .1f}, {1, .97f, .9f}, 4, {.18f, .34f, .75f}, {.6f, .72f, .9f}}, Sky{"graySunset", {1, .09f, -.25f}, {1, .5f, .22f}, 2.2f, {.12f, .17f, .36f}, {.75f, .5f, .34f}}, Sky{"grayOver", {.2f, 1, .1f}, {1, 1, 1}, .15f, {.42f, .45f, .5f}, {.5f, .52f, .55f}}}) {
            auto l = gray();
            l.sun = s.sun, l.sunColor = s.color, l.sunlight = s.light, l.zenith = s.zenith, l.horizon = s.horizon;
            natural(l.look, meters);
            views.push_back({s.name, l, {.eye = {0, 2.1f, -7}, .target = {0, .7f, 0}, .fov = 55}, 0});
        }
        auto settle = [&](View& v, const std::vector<Matrix>& poses, double most) { // Until the light is there: the jobs tell nothing, so wait.
            const auto t = Clock::now();
            while (ms(t) < most)
                light.poll(), light.sky(v.level, jobs), light.render(v.level, poses, v.cam, uint16_t(w), uint16_t(h), v.level.look, 0, dst.buffer.idx), bgfx::frame();
        };
        auto save = [&](const std::string& name) {
            const auto pix = dst.read();
            std::ofstream(out / (name + ".rgba"), std::ios::binary).write(reinterpret_cast<const char*>(pix.data()), std::streamsize(pix.size()));
        };
        for (auto& v : views) {
            if (!only.empty() && ("," + only + ",").find("," + v.name + ",") == std::string::npos)
                continue;
            light.plantLimit(v.plants), light.prepare(v.level, jobs);
            const auto poses = v.level.matrices();
            const bool lit = meters > 0 || v.name.starts_with("walkwayR") || v.name.starts_with("walkwayN");
            settle(v, poses, lit ? 4000 : 700);
            if (mode == "shots") {
                light.cut(); // Then the same number of pictures, so that two runs agree.
                for (int i = 0; i < 40; i++)
                    light.render(v.level, poses, v.cam, uint16_t(w), uint16_t(h), v.level.look, 0, dst.buffer.idx), i < 39 ? void(bgfx::frame()) : void();
                save(v.name), print(v.name);
                continue;
            }
            std::vector<double> gpu, cpu, whole;
            const int count = 400;
            for (int i = 0; i < count; i++) {
                auto cam = v.cam;
                if (mode == "walk") {
                    const float far_ = float(i) * .06f; // 6 cm each picture.
                    cam.eye.z += far_, cam.target.z += far_;
                }
                const auto t = Clock::now();
                light.poll(), light.render(v.level, poses, cam, uint16_t(w), uint16_t(h), v.level.look, 0, dst.buffer.idx);
                cpu.push_back(ms(t)), bgfx::frame(), whole.push_back(ms(t));
                auto* s = bgfx::getStats();
                gpu.push_back(double(s->gpuTimeEnd - s->gpuTimeBegin) * 1000 / double(s->gpuTimerFreq));
            }
            auto at = [](std::vector<double> x, double part) { std::ranges::sort(x); return x[size_t(double(x.size() - 1) * part)]; };
            print("TIME", api, w, h, mode, v.name, "natural", meters, "gpu", at(gpu, .5), "cpu", at(cpu, .5), "frame", at(whole, .5), "p95", at(whole, .95), "worst", at(whole, 1));
        }
    });
}
