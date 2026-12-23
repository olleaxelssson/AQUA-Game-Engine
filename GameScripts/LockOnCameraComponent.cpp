#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, speed;
    size_t target = player;
    bool was = false;
    explicit Code(const Component& c) : reach(c.values.at("reach")), speed(c.values.at("speed")) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    bool sees(size_t i) const {
        const auto from = world->middle(), way = world->position(i) - from;
        if (world->hidden().contains(i) || length(way) > reach)
            return false;
        auto wall = world->physics().raycast(from, way, length(way), 0xffff, i);
        return !wall || world->object(wall->object).body != Body::Fixed;
    }
    void update(float dt) override {
        const bool down = world->walker() && world->held(Act::Aim), press = !std::exchange(was, down) && down;
        if (!down)
            return void(target = player);
        const auto look = world->aim();
        if (press) {
            float best = .8f;
            for (size_t i = 0; i < world->size(); i++) {
                auto* health = findComponent(world->object(i), "HealthComponent");
                if (!health || !health->values.contains("who") || health->values.at("who") < 1 || !sees(i))
                    continue;
                if (const float near = dot(unit(world->position(i) - world->middle()), look); near > best)
                    best = near, target = i;
            }
        }
        if (target == player)
            return;
        if (!sees(target))
            return void(target = player);
        const auto way = unit(world->position(target) - world->middle() - Vec3{0, .5f, 0});
        const float part = std::min(1.f, dt * speed);
        world->turn(wrap(yawOf(way) - yawOf(look)) * part, (std::asin(std::clamp(way.y, -1.f, 1.f)) - std::asin(std::clamp(look.y, -1.f, 1.f))) * part);
        world->label(world->position(target), "( + )", {1, .35f, .25f}, 28);
    }
};
Script script({"LockOnCameraComponent",
               "Holding the right mouse button turns the view to an enemy and stays on it. Enemies are objects with a Health of their own",
               {{"reach", 25, 1, 1000, false, "Meters"},
                {"speed", 10, .1f, 100, false, "How fast the view turns there"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
