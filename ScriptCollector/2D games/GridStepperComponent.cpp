#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float tile, seconds;
    bool repeats;
    float part = 1;
    bool held = false;
    Vec3 from, to;
    explicit Code(const Component& c) : tile(c.values.at("tile")), seconds(c.values.at("seconds")), repeats(c.values.at("repeats") > 0) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        if (world->plane() == Plane::None)
            throw std::runtime_error("it is for 2D levels");
        from = to = world->object(self).transform.position;
    }
    void update(float dt) override {
        if (part < 1) {
            part = std::min(1.f, part + dt / seconds);
            return world->move(self, mix(from, to, part), world->object(self).transform.rotation);
        }
        const auto keys = world->way();
        const bool down = std::abs(keys.x) + std::abs(keys.y) > .3f, may = down && (repeats || !held);
        held = down;
        if (!may)
            return;
        const auto way = std::abs(keys.x) >= std::abs(keys.y) ? Vec3{keys.x > 0 ? 1.f : -1.f, 0, 0} : Vec3{0, keys.y > 0 ? 1.f : -1.f, 0};
        from = world->object(self).transform.position;
        if (world->physics().raycast(from, way, tile * .95f, 0xffff, self))
            return;
        to = from + way * tile, part = 0, sound();
    }
};
Script script({"GridStepperComponent",
               "Goes one tile for each press of W, A, S or D, if the way is free: a puzzle game or a board game seen from above",
               {{"tile", 1, .05f, 100, false, "Meters of one tile"},
                {"seconds", .12f, .01f, 10, false, "For one tile"},
                {"repeats", 1, 0, 1, true, "It goes on while the key is down"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
