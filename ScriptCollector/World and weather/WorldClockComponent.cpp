#include <engine/component.hpp>
#include <engine/math.hpp>
#include <ctime>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, size, height;
    explicit Code(const Component& c) : reach(c.values.at("reach")), size(c.values.at("size")), height(c.values.at("height")) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void update(float) override {
        if (away() > reach || world->hidden().contains(self))
            return;
        float hour = world->air().hour;
        if (hour < 0) {
            const auto now = std::time(nullptr);
            const auto* real = std::localtime(&now);
            hour = float(real->tm_hour) + float(real->tm_min) / 60;
        }
        const int minutes = int(std::round(hour * 60)) % 1440;
        const auto two = [](int n) { return (n < 10 ? "0" : "") + std::to_string(n); };
        world->label(world->position(self) + Vec3{0, world->object(self).transform.scale.y / 2 + height, 0}, two(minutes / 60) + ":" + two(minutes % 60), {1, .95f, .8f}, size);
    }
};
Script script({"WorldClockComponent",
               "Shows the time of the Day over this object, such as 14:30. Without a Day it is the real time",
               {{"reach", 12, .1f, 1000, false, "Meters from the player"},
                {"size", 30, 4, 200, false, "Of the letters"},
                {"height", .6f, -100, 100, false, "Meters over the object"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
