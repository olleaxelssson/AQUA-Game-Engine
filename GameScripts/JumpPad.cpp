#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height;
    explicit Code(const Component& c) : height(c.values.at("height")) {}
    void start() override {
        if (world->plane() == Plane::Above)
            throw std::runtime_error("nobody can jump in a level that is seen from above");
    }
    void touch(size_t other, bool begin) override {
        if (!begin)
            return;
        if (other == player)
            world->launch(height);
        else if (auto& o = world->object(other); o.body == Body::Dynamic)
            world->physics().impulse(other, {0, o.mass * (std::sqrt(2 * 9.81f * height) - world->physics().velocity(other).y), 0});
        else
            return;
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
};
Script script({"JumpPad",
               "Throws up the player and the dynamic objects that touch it",
               {{"height", 4, .1f, 100, false, "Meters up"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
} // namespace
