#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    static constexpr float wide = 560, open = 100 * pi / 180;
    float reach;
    std::string names;
    std::vector<std::pair<size_t, size_t>> marks;
    std::vector<Control> parts;
    explicit Code(const Component& c) : reach(c.values.at("reach")), names(c.text) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        static const Color colors[]{{1, .8f, .3f}, {.95f, .35f, .3f}, {.4f, .75f, 1}, {.5f, .95f, .5f}};
        size_t kind = 0;
        for (auto& one : splitNames(names)) {
            for (auto i : world->find(one))
                if (marks.size() < 60)
                    marks.emplace_back(i, kind);
            kind++;
        }
        parts.push_back(part("Canvas", "", {{"order", 4}}));
        parts.push_back(part("Image", "", {{"anchor_y", 0}, {"y", 16}, {"width", wide}, {"height", 32}, {"red", .05f}, {"green", .07f}, {"blue", .09f}, {"opacity", .55f}, {"corner", 6}}));
        for (auto* word : {"N", "NE", "E", "SE", "S", "SW", "W", "NW"})
            parts.push_back(part("Text", word, {{"anchor_y", 0}, {"y", 16}, {"width", 60}, {"height", 32}, {"size", word[1] ? 16.f : 22.f}, {"align", 1}}));
        for (auto& m : marks) {
            const auto c = colors[m.second % std::size(colors)];
            parts.push_back(part("Image", "", {{"anchor_y", 0}, {"y", 40}, {"width", 10}, {"height", 10}, {"corner", 5}, {"red", c.r}, {"green", c.g}, {"blue", c.b}}));
        }
    }
    void put(Control& c, float angle, bool shows) {
        const float x = angle / (open / 2) * wide / 2;
        c.settings.values["x"] = x, c.settings.values["opacity"] = shows && std::abs(x) < wide / 2 - 12 ? 1.f : 0.f;
    }
    void update(float) override {
        if (!world->walker())
            return;
        const float yaw = yawOf(world->aim());
        for (int i = 0; i < 8; i++)
            put(parts[size_t(i) + 2], wrap(float(i) * pi / 4 - yaw), true);
        for (size_t i = 0; i < marks.size(); i++) {
            const auto way = world->position(marks[i].first) - world->middle();
            put(parts[i + 10], wrap(yawOf(way) - yaw), !world->hidden().contains(marks[i].first) && length(way) < reach);
        }
    }
    std::vector<Control*> screen() override { return pointers(parts); }
};
Script script({.name = "CompassBarComponent",
               .help = "A band at the top with north, east, south and west. Text: the names of objects to show on it, such as Goal, Enemy",
               .fields = {{"reach", 200, 1, 100000, false, "Meters from which an object shows"}},
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
