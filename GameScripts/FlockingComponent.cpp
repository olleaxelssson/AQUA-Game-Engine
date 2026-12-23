#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, sees, radius;
    Vec3 home, way;
    std::vector<std::pair<size_t, Vec3>> others;
    explicit Code(const Component& c) : speed(c.values.at("speed")), sees(c.values.at("sees")), radius(c.values.at("radius")) {}
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        home = world->position(self);
        const float turn = float(self) * 2.4f;
        way = world->plane() == Plane::None ? Vec3{std::sin(turn), 0, std::cos(turn)} : Vec3{std::cos(turn), std::sin(turn), 0};
        for (size_t i = 0; i < world->size(); i++)
            if (i != self && findComponent(world->object(i), "FlockingComponent"))
                others.emplace_back(i, world->position(i));
    }
    void update(float dt) override {
        auto t = world->object(self).transform;
        Vec3 apart, along, middle;
        float count = 0;
        for (auto& [i, before] : others) {
            const auto at = world->position(i), went = at - std::exchange(before, at), to = at - t.position;
            const float far = length(to);
            if (far > sees || world->hidden().contains(i))
                continue;
            count++, middle = middle + to, along = along + unit(went, {0, 0, 0});
            if (far < sees * .4f)
                apart = apart - unit(to, {0, 1, 0}) * (1 - far / (sees * .4f));
        }
        Vec3 want = apart * 2.5f;
        if (count > 0)
            want = want + middle * (.6f / (count * sees)) + along * (1 / count);
        const auto back = home - t.position;
        want = want + unit(back) * std::max(0.f, length(back) / radius - .6f) * 3;
        if (auto wall = world->physics().raycast(t.position, way, speed * .8f + .1f, 0xffff, self))
            want = want + wall->normal * 4;
        way = unit(way + want * std::min(1.f, dt * 3), way);
        if (world->plane() != Plane::None)
            way = unit(Vec3{way.x, way.y, 0}, {1, 0, 0});
        t.position = t.position + way * (speed * dt);
        if (world->plane() == Plane::None)
            t.rotation.y += wrap(-std::atan2(way.x, way.z) - t.rotation.y) * std::min(1.f, dt * 6);
        world->move(self, t.position, t.rotation);
    }
};
Script script({"FlockingComponent",
               "Flies in a group with all others that have this: birds, fish and insects",
               {{"speed", 4, .1f, 100, false, "Meters per second"},
                {"sees", 4, .1f, 100, false, "Meters to the others that it follows"},
                {"radius", 12, 1, 10000, false, "Meters that it stays around its start"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
