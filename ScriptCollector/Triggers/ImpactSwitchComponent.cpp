#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, seconds;
    int channel;
    float left = 0;
    std::vector<size_t> all;
    std::map<size_t, float> fast;
    bool sent = false;
    explicit Code(const Component& c) : speed(c.values.at("speed")), seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void touch(size_t other, bool begin) override {
        if (begin && other != player && world->object(other).body == Body::Dynamic)
            all.push_back(other);
    }
    void update(float dt) override {
        for (auto i : std::exchange(all, {}))
            if (fast[i] >= speed)
                left = seconds, tell(true), sound();
        for (auto& [i, far] : world->around(world->position(self), length(world->object(self).transform.scale) + 3))
            if (world->object(i).body == Body::Dynamic)
                fast[i] = length(world->physics().velocity(i));
        if (sent && seconds > 0 && (left -= dt) <= 0)
            tell(false);
    }
    std::vector<float> save() const override { return {left, float(sent)}; }
    void load(const std::vector<float>& v) override { left = v.at(0); tell(v.at(1) > 0); }
};
Script script({"ImpactSwitchComponent",
               "On when something hits it hard enough: a wall, a bell or a glass. Slow touches do nothing",
               {{"speed", 4, .1f, 1000, false, "Meters per second of a dynamic object"},
                {"seconds", .5f, 0, 3600, false, "How long it stays on. 0: for good"},
                {"channel", 1, 0, 64, true, "On after a hard hit"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
