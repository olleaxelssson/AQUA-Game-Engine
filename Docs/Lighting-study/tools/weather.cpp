// The same camera at many hours and in rain, and then a fast change with each step between two pictures. weather <api> <runtime> <out> <meters>
#include "window.hpp"
#include <engine/math.hpp>
template <class P> void natural(P& post, float meters) {
    if constexpr (requires { post.natural; })
        post.natural = meters;
}
int main(int argc, char** argv) {
    return withGraphics(argv[1], [&] {
        constexpr int w = 1280, h = 720;
        Lighting light(fs::path(argv[2]) / "shaders");
        Jobs jobs{};
        Target dst{uint16_t(w), uint16_t(h)};
        const fs::path out = argv[3];
        fs::create_directories(out);
        auto base = Level::load("D:/Github/Engine/build/lighting/work/Runtime/assets/Forest.level");
        natural(base.look, std::stof(argv[4]));
        light.plantLimit(10000);
        const Camera cam{.eye = {0, 2, -3}, .target = {8, 2.4f, 18}, .farPlane = 900};
        light.prepare(base, jobs);
        const auto poses = base.matrices();
        auto l = base;
        auto frame = [&](const Air& air, bool read) {
            setAir(l, base, air), light.air(air), light.sky(l, jobs), light.poll();
            light.render(l, poses, cam, w, h, l.look, 0, dst.buffer.idx);
            return read ? dst.read() : (bgfx::frame(), Picture{});
        };
        auto save = [&](const std::string& name, const Picture& p) { std::ofstream(out / (name + ".rgba"), std::ios::binary).write(reinterpret_cast<const char*>(p.data()), std::streamsize(p.size())); };
        struct Moment { const char* name; Air air; };
        for (auto& m : {Moment{"1-sunrise", {.hour = 7}}, Moment{"2-noon", {.hour = 12}}, Moment{"3-partcloud", {.hour = 14, .clouds = .5f}}, Moment{"4-sunset", {.hour = 17.2f}}, Moment{"5-night", {.hour = 23}}, Moment{"6-overcast", {.hour = 12, .clouds = 1, .gloom = .8f}}, Moment{"7-rain", {.hour = 12, .rain = 1, .clouds = 1}}}) {
            for (int i = 0; i < 260; i++)
                Sleep(8), frame(m.air, false);
            save(m.name, frame(m.air, true));
        }
        // Three hours and a storm in 6 seconds.
        Picture last;
        double worst = 0, mean = 0;
        int at = 0;
        for (int i = 0; i <= 360; i++) {
            const float t = float(i) / 360;
            Air air{.hour = 15 + 3 * t, .clouds = t, .gloom = t * .7f};
            Sleep(8);
            auto now = frame(air, i % 3 == 0);
            if (i % 3)
                continue;
            if (i % 60 == 0)
                save("change-" + std::to_string(i / 60), now);
            if (!last.empty()) {
                double sum = 0;
                for (size_t k = 0; k < now.size(); k += 4)
                    sum += std::abs(int(now[k + 1]) - int(last[k + 1]));
                sum /= w * h, mean += sum / 120;
                if (sum > worst)
                    worst = sum, at = i;
            }
            last = std::move(now);
        }
        print("fast change: mean step", mean, "largest step", worst, "at", at);
    });
}
