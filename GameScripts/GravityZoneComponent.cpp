#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float times;
    std::set<size_t> in;
    explicit Code(const Component& c) : times(c.values.at("times")) {}
    void touch(size_t other, bool begin) override { begin ? void(in.insert(other)) : void(in.erase(other)); }
    void update(float dt) override {
        for (auto i : in)
            if (i == player)
                world->boost({1, 1, 1, times});
            else if (auto& o = world->object(i); o.body == Body::Dynamic && !world->hidden().contains(i))
                world->physics().impulse(i, {0, 9.81f * (1 - times) * o.mass * dt, 0});
    }
};
Script script({"GravityZoneComponent",
               "Changes the gravity for all that is in this trigger: the moon, or a heavy planet",
               {{"times", .3f, .02f, 10, false, "1: the usual gravity. Less: things fall slowly"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
