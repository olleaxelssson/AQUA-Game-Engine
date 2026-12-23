#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float high, left = 0;
    Vec3 ahead, top;
    explicit Code(const Component& c) : high(c.values.at("high")) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float dt) override {
        auto* walker = world->walker();
        if (!walker)
            return;
        const auto feet = walker->feet();
        if (left > 0) {
            left -= dt;
            if (feet.y < top.y + .05f)
                world->launch(.12f), world->carry({0, 2.5f, 0});
            else
                world->launch(0), world->carry(ahead * 3);
            if (dot(top - feet, ahead) < .1f)
                left = 0;
            return;
        }
        const auto way = world->way();
        if (length(way) < .1f || (walker->grounded() && !world->held(Act::Jump)))
            return;
        ahead = unit(flat(way));
        auto& sim = world->physics();
        const auto wall = sim.raycast(feet + Vec3{0, .6f, 0}, ahead, .8f);
        if (!wall || world->object(wall->object).body != Body::Fixed || std::abs(wall->normal.y) > .3f)
            return;
        const auto over = feet + ahead * (wall->distance + .35f) + Vec3{0, high + .3f, 0};
        const auto edge = sim.raycast(over, {0, -1, 0}, high - .3f);
        if (!edge || edge->normal.y < .7f || edge->distance < .02f)
            return;
        if (sim.raycast(edge->point + Vec3{0, .05f, 0}, {0, 1, 0}, 1.75f) || sim.raycast(feet + Vec3{0, 1.7f, 0}, {0, 1, 0}, std::max(.1f, edge->point.y - feet.y)))
            return;
        top = edge->point, left = 2;
    }
};
Script script({"ClimbingComponent",
               "The player climbs onto edges: jump at a wall that is not too high",
               {{"high", 2.2f, .7f, 10, false, "The highest edge, in meters above the feet"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
