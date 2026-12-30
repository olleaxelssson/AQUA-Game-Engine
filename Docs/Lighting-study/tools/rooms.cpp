// Two rooms with thin walls in the open: one with a narrow doorway, and a closed one beside it. rooms <runtime> <out>
#include "window.hpp"
#include <engine/math.hpp>
int main(int, char** argv) {
    return withGraphics("d3d11", [&] {
        constexpr int w = 1280, h = 720;
        Lighting light(fs::path(argv[1]) / "shaders");
        Jobs jobs{};
        Target dst{uint16_t(w), uint16_t(h)};
        fs::create_directories(argv[2]);
        auto base = Level::load("D:/Github/Engine/build/lighting/work/Runtime/assets/Forest.level");
        auto level = base;
        level.objects.clear(), level.look.fog = 0;
        auto box = [&](Vec3 at, Vec3 size) {
            Object o;
            o.name = "Wall", o.transform.position = at, o.transform.scale = size, o.material.color = {.7f, .7f, .7f}, o.material.roughness = 1;
            level.objects.push_back(o);
        };
        const float t = .1f;
        box({0, -.5f, 0}, {90, 1, 90});
        box({0, 3, 0}, {12, t, 6});                                            // Roof over both.
        box({-6, 1.5f, 0}, {t, 3, 6}), box({0, 1.5f, 0}, {t, 3, 6}), box({6, 1.5f, 0}, {t, 3, 6});
        box({0, 1.5f, 3}, {12, 3, t}), box({3, 1.5f, -3}, {6, 3, t});          // The right room is closed.
        box({-4.7f, 1.5f, -3}, {2.6f, 3, t}), box({-1.3f, 1.5f, -3}, {2.6f, 3, t}), box({-3, 2.6f, -3}, {.8f, .8f, t}); // A doorway of 0.8 m.
        const auto poses = level.matrices();
        const struct { const char* name; Camera cam; } views[]{{"door", {.eye = {-5, 1.6f, 2.5f}, .target = {-2.5f, 1.2f, -3}, .fov = 70}}, {"closed", {.eye = {1, 1.6f, 2.5f}, .target = {4, 1.2f, -3}, .fov = 70}}, {"outside", {.eye = {-9, 2.5f, -11}, .target = {0, 1.2f, 0}, .fov = 60}}};
        for (float meters : {0.f, 32.f, 200.f}) {
            level.look.natural = std::min(meters, 32.f);
            auto l = level;
            if (meters > 100) { // A RoomLight that somebody made around both, in place of the light of the level.
                l.look.natural = 0;
                Object o;
                o.name = "Room", o.model.clear(), o.transform.position = {0, 1.5f, 0}, o.transform.scale = {12.2f, 3.2f, 6.2f}, o.components = {{"RoomLight", {{"spacing", 1.f}}}};
                l.objects.push_back(o);
            }
            const auto at = l.matrices();
            light.prepare(l, jobs);
            for (auto& v : views) {
                for (int i = 0; i < 350; i++)
                    Sleep(8), light.sky(l, jobs), light.poll(), light.render(l, at, v.cam, w, h, l.look, 0, dst.buffer.idx), bgfx::frame();
                light.render(l, at, v.cam, w, h, l.look, 0, dst.buffer.idx);
                const auto p = dst.read();
                double sum = 0;
                for (size_t k = 1; k < p.size(); k += 4) sum += p[k];
                print(v.name, meters, "mean green", sum / (w * h));
                std::ofstream(fs::path(argv[2]) / (std::string(v.name) + "-" + std::to_string(int(meters)) + ".rgba"), std::ios::binary).write(reinterpret_cast<const char*>(p.data()), std::streamsize(p.size()));
            }
        }
    });
}
