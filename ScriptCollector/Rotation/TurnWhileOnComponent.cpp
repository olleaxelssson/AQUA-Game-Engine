#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float x, y, z, seconds;
    int channel;
    float part = 0;
    Vec3 home;
    explicit Code(const Component& c)
        : x(c.values.at("x")), y(c.values.at("y")), z(c.values.at("z")), seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))) {}
    void start() override { home = world->object(self).transform.rotation; }
    void update(float dt) override {
        const float before = part;
        part = std::clamp(part + (world->on(channel) ? dt : -dt) / seconds, 0.f, 1.f);
        if (part != before)
            world->move(self, world->object(self).transform.position, home + Vec3{x, y, z} * (ease(part) * pi / 180));
    }
    std::vector<float> save() const override { return {part}; }
    void load(const std::vector<float>& v) override { part = v.at(0); }
};
Script script({"TurnWhileOnComponent",
               "Turns by an angle while a channel is on, and back after: a lid, a lever, a flap or a bridge",
               {{"x", 90, -720, 720, false, "Degrees"},
                {"y", 0, -720, 720, false, "Degrees"},
                {"z", 0, -720, 720, false, "Degrees"},
                {"seconds", .6f, .02f, 600, false, "For the turn"},
                {"channel", 1, 1, 64, true, "While this channel is on"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
