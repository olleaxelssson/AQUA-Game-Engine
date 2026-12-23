#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float up, side, back;
    Act key;
    float yaw = 0, pitch = 0;
    std::minstd_rand random{std::random_device{}()};
    bool down = true;
    explicit Code(const Component& c) : up(c.values.at("up")), side(c.values.at("side")), back(c.values.at("back")), key(Act(int(c.values.at("key")))) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    bool pressed(Act act) {
        const bool now = world->held(act);
        return !std::exchange(down, now) && now;
    }
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float dt) override {
        if (pressed(key)) {
            const float right = any(-side, side) * pi / 180, high = up * pi / 180;
            yaw += right, pitch += high;
            world->turn(right, high);
        }
        const float part = approach(back, dt);
        world->turn(-yaw * part, -pitch * part);
        yaw -= yaw * part, pitch -= pitch * part;
    }
};
Script script({"AttackKickComponent",
               "The view jumps up a little when the player attacks, and comes back",
               {{"up", 1.2f, 0, 45, false, "Degrees up"},
                {"side", .4f, 0, 45, false, "Degrees to a side, by chance"},
                {"back", 8, .1f, 100, false, "How fast it comes back"},
                {"key", 1, 0, 6, true, "The key of the player", "Use\0Attack\0Jump\0Dash\0Reload\0Aim\0Crouch\0"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
