// How long fog shows light that is gone, and how much it flickers when nothing moves. trail <api> <runtime folder> <out folder>
#include "window.hpp"
#include <engine/math.hpp>
int main(int argc, char** argv) {
    return withGraphics(argv[1], [&] {
        constexpr int w = 1280, h = 720;
        Lighting light(fs::path(argv[2]) / "shaders");
        Jobs jobs{};
        Target dst{uint16_t(w), uint16_t(h)};
        const fs::path out = argv[3];
        fs::create_directories(out);
        Level l;
        l.lights.clear(), l.sunlight = 3, l.sun = {.5f, .6f, .6f}, l.ambient = .15f, l.look.fog = .03f, l.look.fogHeight = 30, l.look.fogLight = 2, l.look.fogStart = 0;
        l.zenith = {.1f, .12f, .2f}, l.horizon = {.2f, .22f, .3f};
        l.objects.push_back(thing("Ground", {0, -.5f, 0}, {80, 1, 80}));
        for (int i = 0; i < 9; i++)
            l.objects.push_back(thing("Post", {i * 2.f - 8, 2.5f, 3}, {.4f, 5, .4f}));
        l.lights.push_back({.position = {-6, 2, 0}, .color = {1, .5f, .2f}, .intensity = 25, .range = 12, .shadows = true});
        Camera cam{.eye = {0, 2, -10}, .target = {0, 2, 0}};
        light.prepare(l, jobs);
        auto frame = [&](bool read) {
            light.render(l, l.matrices(), cam, w, h, l.look, 0, dst.buffer.idx);
            return read ? dst.read() : (bgfx::frame(), Picture{});
        };
        auto still = [&] { for (int i = 0; i < 90; i++) frame(false); return frame(true); };
        auto away = [&](const Picture& a, const Picture& b) { // The mean, and that of the worst block of 32 x 32.
            double all = 0, worst = 0;
            for (int y = 0; y + 32 <= h; y += 32)
                for (int x = 0; x < w; x += 32) {
                    double sum = 0;
                    for (int j = 0; j < 32; j++)
                        for (int i = 0; i < 32 * 4; i++)
                            sum += std::abs(int(a[size_t((y + j) * w + x) * 4 + size_t(i)]) - int(b[size_t((y + j) * w + x) * 4 + size_t(i)]));
                    all += sum, worst = std::max(worst, sum / (32 * 32 * 3));
                }
            return std::pair{all / (w * (h / 32 * 32) * 3), worst};
        };
        auto save = [&](const char* name, const Picture& p) { std::ofstream(out / (std::string(name) + ".rgba"), std::ios::binary).write(reinterpret_cast<const char*>(p.data()), std::streamsize(p.size())); };
        auto last = still();
        double noise = 0, worst = 0;
        for (int i = 0; i < 30; i++) {
            auto next = frame(true);
            const auto [m, b] = away(last, next);
            noise += m / 30, worst = std::max(worst, b), last = std::move(next);
        }
        print("still: mean change between pictures", noise, "worst block", worst);
        auto after = [&](const char* what, auto change) {
            still();
            const auto before = l;
            const auto view = cam;
            change();
            light.cut();
            const auto goal = still();
            const auto next = l;
            const auto turned = cam;
            l = before, cam = view, light.cut(), still();
            l = next, cam = turned;
            std::string line = what;
            for (int i = 0; i < 40; i++) {
                const auto now = frame(true);
                const auto [m, b] = away(now, goal);
                if (i == 0 || i == 3 || i == 7 || i == 15 || i == 23 || i == 39)
                    line += "  " + std::to_string(i) + ": " + std::to_string(b).substr(0, 5);
                if (i == 7) save((std::string(what) + "-8").c_str(), now), save((std::string(what) + "-goal").c_str(), goal);
            }
            print(line);
            l = before, cam = view;
        };
        after("lamp-off", [&] { l.lights[0].intensity = 0; });
        after("lamp-moved", [&] { l.lights[0].position.x = 5; });
        after("sun-off", [&] { l.sunlight = .1f; });
        after("camera-turned", [&] { cam.target = {6, 2, 0}; });
        // A lamp that moves 5 m/s at 60 pictures a second, beside the picture that it should be.
        still();
        for (int i = 0; i < 60; i++)
            l.lights[0].position.x = -6 + i * .0833f, last = frame(true);
        light.cut();
        const auto [m, b] = away(last, still());
        save("moving-goal", dst.read()), save("moving", last), print("moving lamp: mean", m, "worst block", b);
    });
}
