#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach;
    int channel;
    bool other;
    std::vector<std::string> names;
    std::vector<size_t> all;
    bool sent = false;
    explicit Code(const Component& c) : reach(c.values.at("reach")), channel(int(c.values.at("channel"))), other(c.values.at("other") > 0), names(splitNames(c.text)) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void start() override {
        for (auto& name : names)
            for (auto i : world->find(name))
                all.push_back(i);
    }
    void update(float) override {
        const auto at = world->position(self);
        bool near = names.empty() && away() < reach;
        for (auto i : all)
            near |= !world->hidden().contains(i) && length(world->position(i) - at) < reach;
        tell(near != other);
    }
};
Script script({.name = "ProximitySensorComponent",
               .help = "On while the player, or an object with a name in the text, is near. Text: such as Crate, Ball. Without text it is the player",
               .fields = {{"reach", 3, .01f, 1000, false, "Meters"},
                          {"channel", 1, 0, 64, true, "On while something is near"},
                          {"other", 0, 0, 1, true, "The other way round: on while nothing is near"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
