#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float grip;
    bool in = false;
    Vec3 slide, walk, last;
    explicit Code(const Component& c) : grip(c.values.at("grip")) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void touch(size_t other, bool begin) override {
        if (other != player)
            return;
        if (begin && !in)
            slide = walk = {}, last = {INFINITY, 0, 0};
        in = begin;
    }
    void update(float dt) override {
        auto* walker = world->walker();
        if (!in || !walker || world->riding())
            return;
        const auto feet = walker->feet(), way = flat(world->way());
        if (std::isfinite(last.x)) {
            const auto real = flat(feet - last) * (1 / dt);
            if (length(real) + .5f < length(slide))
                slide = real;
        } else
            slide = walk = way;
        last = feet;
        walk = mix(walk, way, approach(12, dt)), slide = mix(slide, way, approach(grip, dt));
        world->carry(slide - walk);
    }
};
Script script({"IceFrictionComponent",
               "The player slides on this object, or in this trigger",
               {{"grip", .8f, .01f, 20, false, "Low: it takes long to start and to stop"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
