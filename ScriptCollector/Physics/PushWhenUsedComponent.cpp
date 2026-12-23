#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, reach;
    explicit Code(const Component& c) : speed(c.values.at("speed")), reach(c.values.at("reach")) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (world->object(self).body != Body::Dynamic)
            throw std::runtime_error("give the object a Dynamic body");
    }
    void update(float) override {
        const float far = away();
        if (far > reach || !world->use(Act::Use, "Push", far))
            return;
        sound();
        world->physics().impulse(self, unit(world->ground(world->position(self) - world->middle())) * (speed * world->object(self).mass));
    }
};
Script script({"PushWhenUsedComponent",
               "The player presses E and this dynamic object is pushed away: a boat, a door on wheels or a heavy box",
               {{"speed", 4, .1f, 200, false, "Meters per second"},
                {"reach", 2, .1f, 100, false, "Meters from the player"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
