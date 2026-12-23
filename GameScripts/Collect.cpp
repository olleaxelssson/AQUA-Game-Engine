#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach;
    int channel, need;
    bool taken = false;
    explicit Code(const Component& c)
        : reach(c.values.at("reach")), channel(int(c.values.at("channel"))), need(int(c.values.at("need"))) {}
    void take() {
        taken = true;
        world->show(self, false);
    }
    void update(float) override {
        auto* walker = world->walker();
        const float half = world->plane() == Plane::None ? .9f : world->plane() == Plane::Side ? .5f : 0; // From the feet to the middle of the player.
        if (world->hidden().contains(self))
            return;
        taken = false; // It came back, from a Spawner.
        if (!walker || length(world->position(self) - (walker->feet() + Vec3{0, half, 0})) > reach + std::max(half, .5f))
            return;
        take();
        if (!world->object(self).sound.file.empty())
            world->play(self);
        const auto name = "taken " + std::to_string(channel);
        const float count = world->kept(name) + 1;
        world->keep(name, count); // Other scripts can read it, also in the next level.
        if (int(count) == need)
            world->send(channel, true);
    }
    std::vector<float> save() const override { return {float(taken)}; }
    void load(const std::vector<float>& v) override {
        if (v.at(0) > 0)
            take();
    }
};
Script script({"Collect",
               "The player takes it by coming near: coins, keys and gems",
               {{"reach", 1.2, .1, 100, false, "Meters from the player"},
                {"channel", 1, 1, 64, true, "Turned on when enough are taken. A Move with this number then opens a door."},
                {"need", 1, 1, 1000, true, "How many of this channel the player must take"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
} // namespace
