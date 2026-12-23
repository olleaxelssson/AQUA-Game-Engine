#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float x, y, z, spin;
    int channel;
    bool done = false;
    bool was = false;
    explicit Code(const Component& c) : x(c.values.at("x")), y(c.values.at("y")), z(c.values.at("z")), spin(c.values.at("spin")), channel(int(c.values.at("channel"))) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    bool went() {
        const bool now = world->on(channel);
        return now != std::exchange(was, now) && now;
    }
    void start() override {
        if (world->object(self).body != Body::Dynamic)
            throw std::runtime_error("give the object a Dynamic body");
    }
    void update(float) override {
        if (channel ? !went() : done)
            return;
        done = true, sound();
        world->physics().impulse(self, Vec3{x, y, z} * world->object(self).mass);
        if (spin != 0)
            world->physics().spin(self, {0, spin * pi / 180, 0});
    }
    std::vector<float> save() const override { return {float(done), float(was)}; }
    void load(const std::vector<float>& v) override { done = v.at(0) > 0, was = v.at(1) > 0; }
};
Script script({"LaunchOnStartComponent",
               "Throws this dynamic object once: when play starts, or when a channel goes on",
               {{"x", 0, -1000, 1000, false, "Meters per second"},
                {"y", 6, -1000, 1000, false, "Meters per second"},
                {"z", 0, -1000, 1000, false, "Meters per second"},
                {"spin", 0, -1000, 1000, false, "Degrees per second around the upright axis"},
                {"channel", 0, 0, 64, true, "When this channel goes on. 0: when play starts"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
