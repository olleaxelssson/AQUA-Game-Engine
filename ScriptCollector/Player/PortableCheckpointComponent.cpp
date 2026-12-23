#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    int uses;
    Act key;
    int done = 0;
    bool down = true;
    explicit Code(const Component& c) : uses(int(c.values.at("uses"))), key(Act(int(c.values.at("key")))) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    bool pressed(Act act) {
        const bool now = world->held(act);
        return !std::exchange(down, now) && now;
    }
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
    }
    void update(float) override {
        auto* walker = world->walker();
        if (!pressed(key) || !walker || !walker->grounded() || (uses && done >= uses))
            return;
        done++, sound();
        world->checkpoint(walker->feet());
        world->move(self, walker->feet() + Vec3{0, world->object(self).transform.scale.y / 2, 0}, world->object(self).transform.rotation);
    }
    std::vector<float> save() const override { return {float(done)}; }
    void load(const std::vector<float>& v) override { done = int(v.at(0)); }
};
Script script({"PortableCheckpointComponent",
               "A flag that the player sets with a key. After a fall or a loss the game goes on there",
               {{"uses", 3, 0, 100000, true, "How often. 0: without an end"},
                {"key", 4, 0, 6, true, "The key of the player", "Use\0Attack\0Jump\0Dash\0Reload\0Aim\0Crouch\0"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
