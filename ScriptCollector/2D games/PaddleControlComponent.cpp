#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, way;
    bool up;
    Vec3 home;
    explicit Code(const Component& c) : speed(c.values.at("speed")), way(c.values.at("way")), up(c.values.at("up") > 0) {}
    void start() override {
        if (world->plane() == Plane::None)
            throw std::runtime_error("it is for 2D levels");
        home = world->object(self).transform.position;
    }
    void update(float dt) override {
        const auto keys = world->way();
        auto t = world->object(self).transform;
        const float now = up ? keys.y : keys.x, step = std::abs(now) > .1f ? (now > 0 ? speed : -speed) * dt : 0;
        if (up)
            t.position.y = std::clamp(t.position.y + step, home.y - way, home.y + way);
        else
            t.position.x = std::clamp(t.position.x + step, home.x - way, home.x + way);
        world->move(self, t.position, t.rotation);
    }
};
Script script({"PaddleControlComponent",
               "Moves with the keys of the player between two edges: a paddle, a basket or a cannon",
               {{"speed", 9, .1f, 200, false, "Meters per second"},
                {"way", 5, .1f, 1000, false, "Meters to each side of its start"},
                {"up", 0, 0, 1, true, "Up and down in place of left and right"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
