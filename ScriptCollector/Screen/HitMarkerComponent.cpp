#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float size, seconds;
    float left = 0;
    bool last = false;
    std::optional<size_t> struck;
    std::vector<Control> parts;
    explicit Code(const Component& c) : size(c.values.at("size")), seconds(c.values.at("seconds")) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        parts.push_back(part("Canvas", "", {{"order", 5}}));
        for (int i = 0; i < 12; i++) {
            const float far = 6 + size * float(i / 4) / 2, x = i % 2 ? far : -far, y = i % 4 < 2 ? far : -far;
            parts.push_back(part("Image", "", {{"x", x}, {"y", y}, {"width", 3.5f}, {"height", 3.5f}, {"corner", 1.5f}, {"opacity", 0}}));
        }
    }
    void hurt(size_t who, float amount, Vec3 from) override {
        if (who != player && amount > 0 && world->walker() && length(from - world->middle()) < .6f)
            left = seconds, last = false, struck = who, sound();
    }
    void update(float dt) override {
        left -= dt;
        if (struck && world->hidden().contains(*struck))
            last = true, struck.reset(), left = seconds;
        for (size_t i = 1; i < parts.size(); i++) {
            auto& v = parts[i].settings.values;
            v["opacity"] = left > 0 ? 1.f : 0.f, v["green"] = v["blue"] = last ? .2f : 1.f;
        }
    }
    std::vector<Control*> screen() override { return pointers(parts); }
};
Script script({"HitMarkerComponent",
               "A small cross in the middle of the picture when the player hits something, and red when it goes away",
               {{"size", 9, 1, 200, false, "Units of a line"},
                {"seconds", .2f, .02f, 10, false, "How long it shows"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
