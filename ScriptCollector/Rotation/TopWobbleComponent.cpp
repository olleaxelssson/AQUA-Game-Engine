#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float angle, seconds, spin;
    float time = 0;
    Vec3 home;
    explicit Code(const Component& c) : angle(c.values.at("angle")), seconds(c.values.at("seconds")), spin(c.values.at("spin")) {}
    void start() override { home = world->object(self).transform.rotation; }
    void update(float dt) override {
        time += dt;
        const float a = time / seconds * 2 * pi, lean = angle * pi / 180;
        world->move(self, world->object(self).transform.position, {home.x + lean * std::sin(a), home.y + wrap(spin * pi / 180 * time), home.z + lean * std::cos(a)});
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"TopWobbleComponent",
               "Wobbles like a spinning top that gets slow",
               {{"angle", 12, 0, 80, false, "Degrees that it leans"},
                {"seconds", 1.2f, .05f, 600, false, "For one round"},
                {"spin", 360, -10000, 10000, false, "Degrees per second that it turns around itself"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
