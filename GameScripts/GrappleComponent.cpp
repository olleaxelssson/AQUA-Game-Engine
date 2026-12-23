#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, speed, left = 0;
    Particles rope;
    explicit Code(const Component& c) : reach(c.values.at("reach")), speed(c.values.at("speed")) { rope.glow = .5f; }
    void start() override {
        if (world->plane() == Plane::Above)
            throw std::runtime_error("it is not for levels from above");
    }
    void update(float dt) override {
        rope.all.clear();
        if (!world->walker() || world->hidden().contains(self))
            return void(left = 0);
        const auto from = world->middle(), way = world->position(self) - from;
        const float far = length(way);
        if (left <= 0) {
            if (far > reach || far < 2 || (world->plane() == Plane::None && dot(unit(way), world->aim()) < .95f))
                return;
            if (auto wall = world->physics().raycast(from, way, far - .3f, 0xffff, self))
                return;
            if (world->use(Act::Use, "Grapple", far))
                left = far / speed + .5f;
            return;
        }
        left -= dt;
        if (world->use(Act::Use, "", -1) || far < 1.5f) {
            left = 0;
            return world->launch(1);
        }
        world->launch(0), world->carry(unit(way) * speed);
        for (int i = 1; i < int(far * 4); i++)
            rope.all.push_back({from + way * (float(i) / (far * 4)), {}, Color{.8f, .7f, .5f}, .8f, .06f, 0});
    }
    const Particles* particles() override { return &rope; }
};
Script script({"GrappleComponent",
               "A hook that pulls the player to it. Look at it and press the Use key",
               {{"reach", 20, 2, 1000, false, "Meters"},
                {"speed", 16, 1, 200, false, "Meters per second"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
