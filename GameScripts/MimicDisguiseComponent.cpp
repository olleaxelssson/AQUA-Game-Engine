#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach;
    int channel;
    bool awake = false;
    explicit Code(const Component& c) : reach(c.values.at("reach")), channel(int(c.values.at("channel"))) {}
    void start() override { world->pace(self, 0); }
    void wake() {
        if (std::exchange(awake, true))
            return;
        if (channel)
            world->send(channel, true);
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void hurt(size_t who, float amount, Vec3) override {
        if (who == self && amount > 0)
            wake();
    }
    void update(float) override {
        if (awake)
            return;
        if (world->walker() && length(world->middle() - world->position(self)) < reach)
            return wake();
        world->pace(self, 0);
    }
    std::vector<float> save() const override { return {float(awake)}; }
    void inspect(Values& v) override { v("awake", awake); }
    void load(const std::vector<float>& v) override {
        if (v.at(0) > 0)
            wake();
    }
};
Script script({"MimicDisguiseComponent",
               "Looks like a thing until the player is near or hits it. Then its other scripts begin, such as EnemyAIComponent",
               {{"reach", 3, .1f, 1000, false, "Meters"},
                {"channel", 0, 0, 64, true, "On from then. 0: none"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
