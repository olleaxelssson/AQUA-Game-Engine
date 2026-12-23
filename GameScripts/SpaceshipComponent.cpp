#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, power, turn, boost;
    int channel;
    bool floats;
    explicit Code(const Component& c)
        : speed(c.values.at("speed")), power(c.values.at("power")), turn(c.values.at("turn") * pi / 180), boost(c.values.at("boost")), channel(int(c.values.at("channel"))), floats(c.values.at("floats") > 0) {}
    void start() override {
        if (world->object(self).body != Body::Dynamic || world->plane() != Plane::None)
            throw std::runtime_error("its body must be Dynamic, in a 3D level");
    }
    void update(float dt) override {
        auto& sim = world->physics();
        const auto box = sim.box(self);
        const bool mine = world->riding() == self, runs = !channel || world->on(channel);
        if (!box || world->hidden().contains(self) || (!mine && !floats))
            return;
        const auto body = sim.pose(self);
        const float mass = world->object(self).mass;
        const Vec3 up = unit(box->axes[1]), ahead = unit(box->axes[2]), right = cross(up, ahead);
        Vec3 want;
        if (mine && runs) {
            const auto stick = world->stick();
            const float lift = float(world->held(Act::Jump)) - float(world->held(Act::Crouch));
            want = ahead * stick.z + right * stick.x + up * lift;
            if (length(want) > 1)
                want = unit(want);
            want = want * (speed * (world->held(Act::Dash) ? boost : 1));
        }
        auto push = (want - body.velocity) * 2;
        const float most = power * (mine && world->held(Act::Dash) ? boost : 1);
        if (length(push) > most)
            push = unit(push) * most;
        sim.impulse(self, (push + Vec3{0, 9.81f, 0}) * (mass * dt));
        Vec3 spin;
        if (mine)
            spin = cross(ahead, world->aim()) * (3 * turn) + cross(up, {0, 1, 0}) * turn;
        sim.spin(self, body.spin + (spin - body.spin) * std::min(1.f, 4 * dt));
        if (mine)
            world->keep("speed", std::round(length(body.velocity) * 3.6f));
    }
};
Script script({"SpaceshipComponent",
               "A dynamic object without weight: a spaceship, a drone or a helicopter. It turns to where the player looks. W, A, S and D move it, Space goes up, C goes down, Q goes faster. Add MountRiderComponent, with Turns off",
               {{"speed", 20, .5f, 500, false, "Meters per second"},
                {"power", 15, .1f, 500, false, "How fast it starts and stops, in m/s each second"},
                {"turn", 80, 1, 360, false, "Degrees per second"},
                {"boost", 3, 1, 50, false, "Times the speed while Q is down"},
                {"channel", 0, 0, 64, true, "The motor only runs while this channel is on, see FuelConsumptionComponent. 0: always"},
                {"floats", 1, 0, 1, true, "It also stays in the air when nobody sits in it"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
