#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height, push, reach;
    float left = 0;
    Vec3 way;
    bool down = true;
    explicit Code(const Component& c) : height(c.values.at("height")), push(c.values.at("push")), reach(c.values.at("reach")) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    bool pressed(Act act) {
        const bool now = world->held(act);
        return !std::exchange(down, now) && now;
    }
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float dt) override {
        auto* walker = world->walker();
        if (!walker)
            return;
        if (pressed(Act::Jump) && !walker->grounded())
            for (int i = 0; i < 8; i++)
                if (auto wall = world->physics().raycast(world->middle(), heading(float(i) * pi / 4), reach); wall && std::abs(wall->normal.y) < .3f) {
                    way = unit(flat(wall->normal)), left = .35f;
                    world->launch(height), sound();
                    break;
                }
        if (walker->grounded())
            left = 0;
        if (left > 0)
            world->carry(way * (push * left / .35f)), left -= dt;
    }
};
Script script({"WallJumpComponent",
               "In the air next to a wall, the jump key throws the player off it",
               {{"height", 1.6f, .1f, 100, false, "Meters up"},
                {"push", 5, 0, 100, false, "Meters per second away from the wall"},
                {"reach", .6f, .35f, 5, false, "Meters from the wall"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
