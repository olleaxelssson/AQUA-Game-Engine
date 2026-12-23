#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, points;
    bool level;
    std::string name;
    float left = 0;
    std::vector<size_t> all;
    explicit Code(const Component& c) : speed(c.values.at("speed")), points(c.values.at("points")), level(c.values.at("level") > 0), name(c.text) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void touch(size_t other, bool begin) override {
        if (begin && other != player && world->object(other).body == Body::Dynamic)
            all.push_back(other);
    }
    void update(float dt) override {
        left -= dt;
        for (auto i : std::exchange(all, {})) {
            auto way = world->position(i) - world->position(self);
            if (level)
                way = world->ground(way);
            world->physics().impulse(i, (unit(way) * speed - world->physics().velocity(i)) * world->object(i).mass);
            if (!name.empty())
                world->keep(name, world->kept(name) + points);
            left = .2f, sound();
        }
        if (left > 0)
            world->tint(self, {{1, .9f, .5f}, left * 4, 2 * left * 5});
    }
};
Script script({.name = "PinballBumperComponent",
               .help = "Throws back each dynamic object that touches it, and gives points. Text: the name of the number, or nothing",
               .fields = {{"speed", 9, .1f, 200, false, "Meters per second"},
                          {"points", 10, -100000, 100000, false, "For each touch"},
                          {"level", 1, 0, 1, true, "Only along the ground"}},
               .needs = ComponentType::Needs::Solid,
               .make = makeBehaviour<Code>,
               .text = true});
}
