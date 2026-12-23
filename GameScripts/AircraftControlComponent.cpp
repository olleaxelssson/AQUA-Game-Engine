#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, power, turn, stall, gas = 0;
    int channel;
    explicit Code(const Component& c)
        : speed(c.values.at("speed")), power(c.values.at("power")), turn(c.values.at("turn") * pi / 180), stall(c.values.at("stall")), channel(int(c.values.at("channel"))) {}
    void start() override {
        if (world->object(self).body != Body::Dynamic || world->plane() != Plane::None)
            throw std::runtime_error("its body must be Dynamic, in a 3D level");
    }
    void update(float dt) override {
        auto& sim = world->physics();
        const auto box = sim.box(self);
        if (!box || world->hidden().contains(self))
            return;
        const bool mine = world->riding() == self;
        const auto body = sim.pose(self);
        const Vec3 up = unit(box->axes[1]), ahead = unit(box->axes[2]);
        const float mass = world->object(self).mass, fast = length(body.velocity), part = std::clamp(dot(body.velocity, ahead) / stall, 0.f, 1.f), wing = part * part;
        const auto stick = mine ? world->stick() : Vec3{};
        gas = !mine || (channel && !world->on(channel)) ? 0 : std::clamp(gas + stick.z * .6f * dt, 0.f, 1.f);
        Vec3 push = ahead * (gas * power) - body.velocity * (power / speed);
        push.y += 9.81f * wing;
        push += (ahead * fast - body.velocity) * (2 * wing);
        sim.impulse(self, push * (mass * dt));
        if (mine) {
            const auto aim = world->aim();
            const auto side = cross({0, 1, 0}, ahead);
            const float bank = std::clamp(dot(aim, unit(side)) * 1.4f, -1.f, 1.f);
            auto want = cross(ahead, aim) * (3 * turn) + cross(up, unit(Vec3{0, 1, 0} + unit(side) * bank)) * (2 * turn) + ahead * (-stick.x * turn * 2);
            if (length(want) > 2 * turn)
                want = unit(want) * (2 * turn);
            sim.spin(self, body.spin + (want - body.spin) * (std::min(1.f, 4 * dt) * wing));
            world->keep("speed", std::round(fast * 3.6f)), world->keep("height", std::round(body.position.y)), world->keep("gas", std::round(gas * 100));
        }
    }
};
Script script({"AircraftControlComponent",
               "A dynamic object flies where the player looks. W and S change the gas, A and D roll. Add MountRiderComponent, with Turns off. {speed}, {height} and {gas} show how it flies. Its front is its blue axis",
               {{"speed", 45, 2, 500, false, "With full gas, in meters per second"},
                {"power", 12, .1f, 200, false, "How fast it gets faster, in m/s each second"},
                {"turn", 50, 1, 360, false, "Degrees per second"},
                {"stall", 14, 1, 200, false, "Below this speed it falls, in meters per second"},
                {"channel", 0, 0, 64, true, "The motor only runs while this channel is on, see FuelConsumptionComponent. 0: always"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
