#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach;
    int channel;
    bool other;
    bool sent = false;
    explicit Code(const Component& c) : reach(c.values.at("reach")), channel(int(c.values.at("channel"))), other(c.values.at("other") > 0) {}
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void update(float) override {
        if (!world->walker())
            return;
        const auto way = world->walker()->feet() - world->position(self);
        tell((way.y > 0) != other && (reach <= 0 || length(flat(way)) < reach));
    }
};
Script script({"HeightTriggerComponent",
               "On while the player is higher than this object: a mountain, a roof or a flight",
               {{"other", 0, 0, 1, true, "The other way round: on while the player is lower"},
                {"reach", 0, 0, 100000, false, "Meters to the sides that count. 0: everywhere"},
                {"channel", 1, 0, 64, true, "On while the player is higher"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
