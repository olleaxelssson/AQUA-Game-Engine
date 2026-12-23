#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height;
    bool down = true;
    explicit Code(const Component& c) : height(c.values.at("height")) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    bool pressed(Act act) {
        const bool now = world->held(act);
        return !std::exchange(down, now) && now;
    }
    void start() override {
        if (world->plane() != Plane::Side)
            throw std::runtime_error("it is for 2D levels from the side");
    }
    void update(float) override {
        if (world->walker() && pressed(Act::Jump) && !world->walker()->grounded())
            world->launch(height), sound();
    }
};
Script script({"FlapControlComponent",
               "Each press of the jump key throws the player up, also in the air: a bird that must not fall",
               {{"height", 1.4f, .1f, 100, false, "Meters up"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
