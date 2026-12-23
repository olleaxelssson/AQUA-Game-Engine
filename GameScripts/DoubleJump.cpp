#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height;
    int jumps, left = 0;
    bool was = true, ground = true;
    explicit Code(const Component& c) : height(c.values.at("height")), jumps(int(c.values.at("jumps"))) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels. Player2D has jumps");
    }
    void update(float) override {
        const bool down = world->held(Act::Jump), press = !std::exchange(was, down) && down;
        auto* walker = world->walker();
        if (!walker)
            return;
        const bool before = std::exchange(ground, walker->grounded()); // The first jump is not one of these.
        if (ground)
            left = jumps;
        else if (press && !before && left > 0)
            left--, world->launch(height);
    }
};
Script script({"DoubleJump",
               "The player can jump again in the air. Add it to one object, for example the player",
               {{"jumps", 1, 1, 100, true, "How many in the air"},
                {"height", 1, .1f, 50, false, "Meters up"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
} // namespace
