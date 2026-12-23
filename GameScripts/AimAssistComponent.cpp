#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, angle, strength;
    explicit Code(const Component& c) : reach(c.values.at("reach")), angle(c.values.at("angle") * pi / 180), strength(c.values.at("strength")) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float dt) override {
        if (!world->walker() || !(world->held(Act::Attack) || world->held(Act::Aim)))
            return;
        const auto from = world->middle() + Vec3{0, .6f, 0}, aim = world->aim();
        float best = std::cos(angle);
        std::optional<Vec3> to;
        for (auto& [i, far] : world->around(from, reach)) {
            if (i == self || !findComponent(world->object(i), "HealthComponent"))
                continue;
            const auto way = world->position(i) - from;
            const float near_ = dot(unit(way), aim);
            if (near_ < best)
                continue;
            if (const auto wall = world->physics().raycast(from, way, length(way)); wall && wall->object != i && world->object(wall->object).body == Body::Fixed)
                continue;
            best = near_, to = unit(way);
        }
        if (!to)
            return;
        const float part = std::min(1.f, strength * dt);
        world->turn(wrap(yawOf(*to) - yawOf(aim)) * part, (std::asin(std::clamp(to->y, -1.f, 1.f)) - std::asin(std::clamp(aim.y, -1.f, 1.f))) * part);
    }
};
Script script({"AimAssistComponent",
               "Helps to aim at something with Health that is almost in the middle, while the player fires or aims",
               {{"reach", 30, 1, 1000, false, "Meters"},
                {"angle", 8, .5f, 90, false, "Degrees from the middle of the picture"},
                {"strength", 3, .1f, 50, false, "High: the view turns quickly"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
