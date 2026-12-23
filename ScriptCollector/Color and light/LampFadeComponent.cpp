#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds;
    int channel;
    bool other;
    float full = 0, now = -1;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))), other(c.values.at("other") > 0) {}
    void start() override {
        if (!findComponent(world->object(self), "Lamp"))
            throw std::runtime_error("give the object a Lamp");
        full = valueOf(*findComponent(world->object(self), "Lamp"), "intensity", 20);
    }
    void update(float dt) override {
        const float to = world->on(channel) != other ? 1.f : 0.f;
        now = now < 0 ? to : now + std::clamp(to - now, -dt / seconds, dt / seconds);
        world->set(self, "Lamp", "intensity", full * ease(now));
    }
};
Script script({"LampFadeComponent",
               "The Lamp of this object goes on and off softly with a channel",
               {{"seconds", 1, .02f, 600, false, "To go on or off"},
                {"other", 0, 0, 1, true, "The other way round: on while the channel is off"},
                {"channel", 1, 1, 64, true, "While this channel is on"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
