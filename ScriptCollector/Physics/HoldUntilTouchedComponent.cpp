#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach;
    int channel;
    bool player;
    bool loose = false;
    std::optional<Physics::Pose> held;
    bool was = false;
    explicit Code(const Component& c) : reach(c.values.at("reach")), channel(int(c.values.at("channel"))), player(c.values.at("player") > 0) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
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
    void touch(size_t, bool begin) override {
        if (begin)
            loose = true;
    }
    void hurt(size_t who, float amount, Vec3) override {
        if (who == self && amount > 0)
            loose = true;
    }
    void update(float) override {
        if (loose)
            return;
        if (went() || (player && away() < reach))
            return void((loose = true, sound()));
        if (!held)
            held = world->physics().pose(self), held->velocity = held->spin = {};
        world->physics().pose(self, *held);
    }
    std::vector<float> save() const override { return {float(loose), float(was)}; }
    void load(const std::vector<float>& v) override { loose = v.at(0) > 0, was = v.at(1) > 0; }
};
Script script({"HoldUntilTouchedComponent",
               "This dynamic object hangs in its place until something hits it, or until a channel goes on: a stone, an icicle or a lamp",
               {{"player", 1, 0, 1, true, "The player can also loosen it by coming near"},
                {"reach", 1.5f, 0, 100, false, "Meters for the player"},
                {"channel", 0, 0, 64, true, "Also when this channel goes on. 0: none"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
