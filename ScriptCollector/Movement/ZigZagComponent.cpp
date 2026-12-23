#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, width, seconds, distance;
    float time = 0;
    Transform home;
    explicit Code(const Component& c) : speed(c.values.at("speed")), width(c.values.at("width")), seconds(c.values.at("seconds")), distance(c.values.at("distance")) {}
    void start() override { home = world->object(self).transform; }
    void update(float dt) override {
        time += dt;
        if (distance > 0 && std::abs(speed) * time >= distance)
            time = 0;
        const auto ahead = heading(-home.rotation.y);
        const Vec3 side{ahead.z, 0, -ahead.x};
        world->move(self, home.position + ahead * (speed * time) + side * (width / 2 * std::sin(time / seconds * 2 * pi)), home.rotation);
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({"ZigZagComponent",
               "Goes ahead and swings from side to side, along its blue axis",
               {{"speed", 2, -100, 100, false, "Meters per second"},
                {"width", 2, 0, 100, false, "Meters from side to side"},
                {"seconds", 2, .1f, 600, false, "For one swing"},
                {"distance", 20, 0, 100000, false, "Meters until it starts again. 0: never"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
