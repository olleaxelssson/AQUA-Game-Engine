#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height, seconds;
    float time = 0;
    Vec3 home;
    explicit Code(const Component& c) : height(c.values.at("height")), seconds(c.values.at("seconds")) {}
    void start() override { home = world->object(self).transform.position; }
    void update(float dt) override {
        time += dt / seconds;
        const float hour = world->air().hour, part = hour < 0 ? time : hour / 12;
        world->move(self, home + Vec3{0, height / 2 * std::sin(part * 2 * pi), 0}, world->object(self).transform.rotation);
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"TideWaterComponent",
               "Goes up and down slowly, as the sea does: two times a day with a Day, or in some seconds",
               {{"height", 1.5f, 0, 1000, false, "Meters between low and high"},
                {"seconds", 60, 1, 100000, false, "For one time up and down in a level without a Day"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
