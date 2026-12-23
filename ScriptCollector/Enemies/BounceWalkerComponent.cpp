#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, drop;
    float yaw = 0;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c) : speed(c.values.at("speed")), drop(c.values.at("drop")) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        yaw = -world->object(self).transform.rotation.y;
    }
    void update(float dt) override {
        auto t = world->object(self).transform;
        const float wide = std::max(t.scale.x, t.scale.z) / 2 + .3f;
        const auto way = heading(yaw);
        if (world->physics().raycast(t.position, way, wide, 0xffff, self) || !world->physics().raycast(t.position + way * wide, {0, -1, 0}, t.scale.y / 2 + drop + .1f, 0xffff, self))
            return void(yaw = wrap(yaw + pi + any(-1.2f, 1.2f)));
        t.position += way * (speed * dt);
        t.rotation.y += wrap(-yaw - t.rotation.y) * approach(10, dt);
        world->move(self, t.position, t.rotation);
    }
    std::vector<float> save() const override { return {yaw}; }
    void load(const std::vector<float>& v) override { yaw = v.at(0); }
};
Script script({"BounceWalkerComponent",
               "Goes straight ahead and takes another way at each wall and edge: a robot, a toy or a beetle",
               {{"speed", 1.5f, .01f, 50, false, "Meters per second"},
                {"drop", 1, .05f, 100, false, "Meters. It does not go down a step that is higher"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
