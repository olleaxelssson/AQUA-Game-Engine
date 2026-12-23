#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, height, used = 0, away = 0, last = 0;
    bool was = true;
    Vec3 off;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), height(c.values.at("height")) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float dt) override {
        const bool down = world->held(Act::Jump), press = !std::exchange(was, down) && down;
        auto* walker = world->walker();
        if (!walker)
            return;
        const float up = walker->feet().y - std::exchange(last, walker->feet().y);
        if (walker->grounded()) {
            used = away = 0;
            return;
        }
        if (away > 0)
            return world->carry(off * (away * 12)), void(away -= dt);
        const auto way = world->way();
        if (used > seconds || length(way) < .1f)
            return;
        const auto ahead = unit(way), side = cross({0, 1, 0}, ahead);
        for (float s : {-1.f, 1.f}) {
            const auto wall = world->physics().raycast(world->middle(), side * s, .75f);
            if (!wall || world->object(wall->object).body != Body::Fixed || std::abs(wall->normal.y) > .3f)
                continue;
            used += dt;
            if (press) {
                off = unit(flat(wall->normal)), away = .4f, used = 0;
                return world->launch(height);
            }
            world->boost({1.15f, 1.15f, 1, .1f});
            if (up < -.5f * dt)
                world->launch(0);
            return;
        }
    }
};
Script script({"WallRunComponent",
               "The player runs along walls: jump beside a wall and keep going. Space jumps off it",
               {{"seconds", 1.5f, .1f, 60, false, "Then the player falls"},
                {"height", 1.2f, .1f, 20, false, "Meters up of the jump off the wall"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
