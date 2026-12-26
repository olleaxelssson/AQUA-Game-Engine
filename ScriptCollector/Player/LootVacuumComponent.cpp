#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, speed;
    std::vector<std::string> names;
    std::vector<size_t> all;
    explicit Code(const Component& c) : reach(c.values.at("reach")), speed(c.values.at("speed")), names(splitNames(c.text)) {}
    void start() override {
        if (names.empty())
            throw std::runtime_error("write the names of the objects");
        for (auto& name : names)
            for (auto i : world->find(name)) {
                auto& o = world->object(i);
                if (o.parent >= 0 || (o.body == Body::Fixed && o.components.empty()))
                    throw std::runtime_error(name + " must have no parent, and a static body only with a component");
                all.push_back(i);
            }
    }
    void update(float dt) override {
        if (!world->walker())
            return;
        for (auto i : all) {
            const auto way = world->middle() - world->position(i);
            const float far = length(way);
            if (far > reach || far < .05f || world->hidden().contains(i))
                continue;
            if (auto& o = world->object(i); o.body == Body::Dynamic)
                world->physics().impulse(i, (way * (speed / far) - world->physics().velocity(i)) * (o.mass * approach(8, dt)));
            else
                world->move(i, o.transform.position + way * std::min(1.f, speed * dt / far), o.transform.rotation);
        }
    }
};
Script script({.name = "LootVacuumComponent",
               .help = "The objects with the names in the text fly to the player who comes near: coins, gems and hearts",
               .fields = {{"reach", 4, .1f, 1000, false, "Meters"},
                          {"speed", 8, .1f, 1000, false, "Meters per second"}},
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
