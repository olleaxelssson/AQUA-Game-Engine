// WaterBench d3d11 Runtime/shaders Projects/Water Docs/Water/images shots all F 1280 720
// The set letter labels the current build. Use bench for timings or walk at 800 x 450 for PNG frames.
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
        const Air dry{.clouds=.22f,.seconds=5};
        std::vector<View> all;
        for(auto name : {"River","Lake","Ocean"})
            all.push_back({name,name,{.eye={0,1.65f,-4},.target={0,.12f,6},.fov=62,.farPlane=900},dry});
        all.push_back({"Beach","Ocean",{.eye={18,3,14},.target={9,0,24},.fov=62,.farPlane=900},dry});
        all.push_back({"Cove","Cove",{.eye={19,8,8},.target={8,0,22},.fov=62,.farPlane=900},dry});
        all.push_back({"Lip","Ocean",{.eye={10,1.35f,8},.target={8,.9f,18},.fov=58,.farPlane=900},dry});
        const bool atmosphere = off.find("atmosphere") != std::string::npos;
        if (atmosphere) {
            all.clear();
            all.push_back({"Canopy","Forest path",{.eye={.9f,1.5f,5},.target={-8,3.2f,9.5f},.fov=62},dry});
            all.push_back({"Trail","Forest path",{.eye={.1f,1.65f,-4},.target={.4f,1.45f,6},.fov=60},dry});
            all.push_back({"Street","Wet street",{.eye={-.4f,1.65f,-7},.target={-.3f,1.35f,4},.fov=62},Air{.clouds=.3f,.wet=1,.seconds=5}});
        }
        for (auto& v : all)
            for (char set : sets) {
                if (only != "all" && ("," + only + ",").find("," + v.name + ",") == std::string::npos)
                    continue;
                const auto began = Clock::now();
                auto base = Level::load(home / "Levels" / (v.level + ".level"));
                if (atmosphere) {
                    const bool street = v.name=="Street";
                    base.look.fog=street?.017f:.025f;
                    base.look.fogHeight=street?14.f:9.f;
                    base.look.fogLight=street?1.1f:1.55f;
                    base.look.fogSun=0;
                    base.look.shafts=0;
                    base.look.bloom=.115f;
                    base.look.threshold=1.15f;
                    base.look.adapt=0;
                    if(!street) {
                        base.sun={-.8f,.36f,.56f};
                        base.sunColor=0xffd69a;
                        base.sunlight=4.2f;
                    }
                }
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
                // Give a still frame four seconds of actual wetting and foam history.
                if (mode == "shots" && (v.level == "Ocean" || v.level=="Cove")) {
                    for(int i=0;i<120;i++){
                        air.seconds=1+i/30.;
                        frame(v.cam); bgfx::frame();
                    }
                    air.seconds=5;
                }
                for (const auto t = Clock::now(); ms(t) < 1500;) // The light of the room comes in jobs that tell nothing.
                    frame(v.cam), bgfx::frame();
                const std::string name = v.name + "-" + set;
                if (mode == "shots") {
                    light.cut();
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


