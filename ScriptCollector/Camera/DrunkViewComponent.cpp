#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float amount, seconds;
    int channel;
    float time = 0, part = 0, side = 0, up = 0;
    explicit Code(const Component& c) : amount(c.values.at("amount")), seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))) {}
    bool on() const { return !channel || world->on(channel); }
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float dt) override {
        part = std::clamp(part + (on() ? dt : -dt) / 2, 0.f, 1.f);
        if (part <= 0)
            return;
        time += dt;
        const float a = time / seconds * 2 * pi, most = amount * pi / 180 * part;
        const float toSide = most * std::sin(a), toUp = most * .5f * std::sin(a * 1.7f);
        world->turn(toSide - side, toUp - up);
        side = toSide, up = toUp;
        world->zoom(1 + .12f * part * std::sin(a * .8f));
    }
};
Script script({"DrunkViewComponent",
               "The view sways and comes and goes: poison, sleep, a dream or too much wine",
               {{"amount", 6, 0, 45, false, "Degrees"},
                {"seconds", 5, .1f, 600, false, "For one round"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
