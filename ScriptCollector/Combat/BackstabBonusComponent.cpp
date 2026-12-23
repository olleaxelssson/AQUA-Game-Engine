#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float times, angle;
    int mine = 0;
    float left = 0;
    explicit Code(const Component& c) : times(c.values.at("times")), angle(c.values.at("angle")) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void hurt(size_t who, float amount, Vec3 from) override {
        if (who != self || amount <= 0)
            return;
        if (mine > 0)
            return void(mine--);
        const auto m = world->pose(self);
        const auto back = unit(flat(Vec3{m.m[8], m.m[9], m.m[10]})) * -1;
        if (dot(back, unit(flat(from - world->position(self)))) < std::cos(angle * pi / 180))
            return;
        mine++, left = .8f, sound();
        world->hurt(self, amount * (times - 1), from);
    }
    void update(float dt) override {
        if (left > 0)
            left -= dt, world->label(world->position(self) + Vec3{0, 1.6f - left, 0}, "From behind!", {1, .4f, .3f}, 26);
    }
};
Script script({"BackstabBonusComponent",
               "A hit from behind counts more. Its front is its blue axis. Use it with HealthComponent for This object",
               {{"times", 3, 1, 100, false, "Times the damage"},
                {"angle", 60, 1, 180, false, "Degrees from straight behind"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
