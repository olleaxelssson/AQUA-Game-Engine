#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    static constexpr float wide = 180;
    float reach;
    bool turns;
    std::vector<std::pair<size_t, size_t>> dots;
    std::vector<Control> parts;
    std::string names;
    explicit Code(const Component& c) : reach(c.values.at("reach")), turns(c.values.at("turns") > 0), names(c.text) {}
    static std::map<std::string, float> dot2(float size, Color c) {
        return {{"anchor_x", 1}, {"anchor_y", 0}, {"width", size}, {"height", size}, {"corner", size / 2}, {"red", c.r}, {"green", c.g}, {"blue", c.b}};
    }
    void put(Control& c, float x, float y, float size) {
        c.settings.values["x"] = -24 - wide / 2 + x + size / 2, c.settings.values["y"] = 24 + wide / 2 + y - size / 2;
    }
    void start() override {
        static const Color colors[]{{.95f, .3f, .25f}, {1, .85f, .3f}, {.35f, .7f, 1}, {.5f, .95f, .5f}, {.9f, .5f, .95f}};
        size_t kind = 0;
        for (auto& one : splitNames(names)) {
            for (auto i : world->find(one))
                if (dots.size() < 200)
                    dots.emplace_back(i, kind);
            kind++;
        }
        parts.push_back(part("Canvas", "", {{"order", 5}}));
        auto back = dot2(wide, {.05f, .08f, .1f});
        back["opacity"] = .75f;
        parts.push_back(part("Image", "", back)), put(parts.back(), 0, 0, wide);
        for (auto& d : dots)
            parts.push_back(part("Image", "", dot2(8, colors[d.second % std::size(colors)])));
        parts.push_back(part("Image", "", dot2(10, {1, 1, 1}))), put(parts.back(), 0, 0, 10);
        auto nose = dot2(5, {1, 1, 1});
        parts.push_back(part("Image", "", nose));
    }
    void update(float) override {
        if (!world->walker())
            return;
        const bool deep = world->plane() == Plane::None;
        const auto at = world->walker()->feet(), look = world->aim();
        const float yaw = deep ? yawOf(look) : 0, c = turns ? std::cos(yaw) : 1, s = turns ? std::sin(yaw) : 0;
        for (size_t i = 0; i < dots.size(); i++) {
            const auto way = world->position(dots[i].first) - at;
            const float x = way.x, y = deep ? way.z : way.y;
            float across = (x * c - y * s) / reach * wide / 2, up = (x * s + y * c) / reach * wide / 2;
            const float far = std::hypot(across, up), edge = wide / 2 - 8;
            if (far > edge)
                across *= edge / far, up *= edge / far;
            put(parts[i + 2], across, -up, 8);
            parts[i + 2].settings.values["opacity"] = world->hidden().contains(dots[i].first) ? 0.f : far > edge ? .45f : 1.f;
        }
        const auto nose = turns || !deep ? Vec3{0, 0, 1} : unit(flat(look));
        put(parts.back(), nose.x * 9, -nose.z * 9, 5);
    }
    std::vector<Control*> screen() override { return pointers(parts); }
};
Script script({.name = "MinimapComponent",
               .help = "A small map in the corner, with the player in the middle. Text: the names of the objects to show, with a comma between them, such as: Enemy, Coin. Each name has its own color",
               .fields = {{"reach", 30, 1, 10000, false, "Meters from the middle to the edge"},
                          {"turns", 1, 0, 1, true, "Up is where the player looks. Off: always the same way"}},
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
