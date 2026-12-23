#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float late, early, air = 0, asked = 1000;
    bool was = true, jumped = false;
    explicit Code(const Component& c) : late(c.values.at("late")), early(c.values.at("early")) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels. Player2D does this itself");
    }
    void update(float dt) override {
        const bool down = world->held(Act::Jump), press = !std::exchange(was, down) && down;
        auto* walker = world->walker();
        if (!walker)
            return;
        asked = press ? 0 : asked + dt;
        if (walker->grounded()) {
            if (air > 0 && !press && asked < early)
                world->launch(world->stride().jump), asked = 1000, jumped = true;
            else
                jumped = press;
            air = 0;
            return;
        }
        air += dt;
        if (press && !jumped && air < late)
            world->launch(world->stride().jump), jumped = true, asked = 1000;
    }
};
Script script({"JumpAssistComponent",
               "Makes jumping feel better: a press just after an edge, or just before the ground, still jumps",
               {{"late", .12f, 0, 1, false, "Seconds after the player left the ground"},
                {"early", .12f, 0, 1, false, "Seconds before the player is on the ground"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
