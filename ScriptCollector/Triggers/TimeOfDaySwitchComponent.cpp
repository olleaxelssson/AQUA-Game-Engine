#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float from, to;
    int channel;
    bool sent = false;
    explicit Code(const Component& c) : from(c.values.at("from")), to(c.values.at("to")), channel(int(c.values.at("channel"))) {}
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void update(float) override {
        const float hour = world->air().hour;
        tell(hour >= 0 && (from <= to ? hour >= from && hour < to : hour >= from || hour < to));
    }
};
Script script({"TimeOfDaySwitchComponent",
               "On between two hours: shops, street lamps and guards. The level needs a Day",
               {{"from", 8, 0, 24, false, "The hour when it goes on"},
                {"to", 18, 0, 24, false, "The hour when it goes off"},
                {"channel", 1, 0, 64, true, "On between them"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
