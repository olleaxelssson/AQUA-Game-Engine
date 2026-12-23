#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float length, angle, seconds;
    float time = 0;
    Transform home;
    explicit Code(const Component& c) : length(c.values.at("length")), angle(c.values.at("angle")), seconds(c.values.at("seconds")) {}
    void start() override { home = world->object(self).transform; }
    void update(float dt) override {
        time += dt;
        const float a = angle * pi / 180 * std::cos(time / seconds * 2 * pi);
        const Vec3 way{std::cos(home.rotation.y), 0, std::sin(home.rotation.y)};
        world->move(self, home.position + way * (length * std::sin(a)) + Vec3{0, length * (1 - std::cos(a)), 0}, home.rotation + Vec3{0, 0, -a});
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"PendulumSwingComponent",
               "Swings on a rope that you do not see: a lamp, a swing or a wrecking ball",
               {{"length", 4, .1f, 1000, false, "Meters of the rope"},
                {"angle", 40, 0, 180, false, "Degrees to each side"},
                {"seconds", 3, .1f, 600, false, "For one swing to and fro"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
