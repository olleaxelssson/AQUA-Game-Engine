#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, power, grip, steer, height, boost, angle = 0;
    bool tracks;
    int channel;
    std::vector<std::pair<size_t, float>> wheels;
    std::string name;
    explicit Code(const Component& c)
        : speed(c.values.at("speed")), power(c.values.at("power")), grip(c.values.at("grip")), steer(c.values.at("steer") * pi / 180), height(c.values.at("height")), boost(c.values.at("boost")),
          tracks(c.values.at("tracks") > 0), channel(int(c.values.at("channel"))), name(c.text) {}
    void start() override {
        if (world->object(self).body != Body::Dynamic || world->plane() != Plane::None)
            throw std::runtime_error("its body must be Dynamic, in a 3D level");
        if (!name.empty())
            for (auto i : world->find(name))
                if (world->object(i).parent == int(self) && world->object(i).transform.position.z > 0)
                    wheels.emplace_back(i, world->object(i).transform.rotation.y);
    }
    void update(float dt) override {
        if (world->hidden().contains(self))
            return;
        auto& sim = world->physics();
        const auto box = sim.box(self);
        if (!box)
            return;
        const auto body = sim.pose(self);
        const float mass = world->object(self).mass, wide = length(box->axes[0]), high = length(box->axes[1]), deep = length(box->axes[2]);
        const Vec3 up = unit(box->axes[1]), ahead = unit(box->axes[2]), right = cross(up, ahead);
        const bool mine = world->riding() == self, runs = !channel || world->on(channel);
        const auto stick = mine ? world->stick() : Vec3{};
        const float now = dot(body.velocity, ahead);
        const bool slides = mine && world->held(Act::Jump);
        const float times = mine && world->held(Act::Dash) ? boost : 1;
        angle += (stick.x * steer / (1 + std::abs(now) / 14) - angle) * std::min(1.f, 8 * dt);
        int down = 0;
        for (int i = 0; i < 4; i++) {
            const float side = i % 2 ? 1.f : -1.f, front = i < 2 ? 1.f : -1.f;
            const auto arm = right * (wide * .9f * side) + ahead * (deep * .8f * front), from = body.position + arm;
            const auto hit = sim.raycast(from, up * -1.f, high + height, 0xffff, self);
            if (!hit)
                continue;
            down++;
            const auto speedHere = body.velocity + cross(body.spin, arm);
            const float press = 1 - std::max(0.f, hit->distance - high) / height, spring = 2 * 9.81f;
            const float lift = std::clamp(press * spring - dot(speedHere, up) * 1.2f * std::sqrt(spring / height), 0.f, 60.f);
            const float turn = !tracks && front > 0 ? angle : 0;
            const auto way = ahead * std::cos(turn) + right * std::sin(turn), across = right * std::cos(turn) - ahead * std::sin(turn);
            const float slip = dot(speedHere, across), hold = grip * (slides && front < 0 ? .15f : 1);
            float push = 0;
            if (runs && stick.z != 0)
                push = std::clamp((stick.z * speed * times * (stick.z < 0 ? .4f : 1) - now) * 3, -power * times * (now > 1 ? 2 : 1), power * times);
            else
                push = -std::clamp(now * 3, -power * .3f, power * .3f);
            sim.impulse(self, (up * lift + way * push - across * std::clamp(slip * hold, -grip * 3, grip * 3)) * (mass / 4 * dt), from);
        }
        if (tracks && down && runs)
            sim.spin(self, body.spin + up * ((stick.x * steer * 3 - dot(body.spin, up)) * std::min(1.f, 6 * dt)));
        for (auto& [i, turn] : wheels) {
            auto t = world->object(i).transform;
            t.rotation.y = turn - angle * 1.5f;
            world->move(i, t.position, t.rotation);
        }
        if (mine && up.y < .3f && length(body.velocity) < 2) {
            world->hint(Act::Reload, "Turn it over", 0);
            if (world->held(Act::Reload)) {
                const auto turn = Quat::axis({0, 1, 0}, yawOf(ahead));
                sim.pose(self, {body.position + Vec3{0, height + high, 0}, {turn.x, turn.y, turn.z, turn.w}, {}, {}});
            }
        }
        if (mine)
            world->keep("speed", std::round(std::abs(now) * 3.6f));
    }
};
Script script({.name = "WheeledVehicleComponent",
               .help = "A dynamic object drives on four springs, with W, A, S and D. Add MountRiderComponent. Space slides, Q goes faster. {speed} shows km/h. Its front is its blue axis. Text: the name of its wheels, objects inside it: the front ones turn",
               .fields = {{"speed", 25, 1, 200, false, "The most, in meters per second"},
                          {"power", 9, .1f, 200, false, "How fast it gets faster, in m/s each second"},
                          {"grip", 9, 0, 100, false, "Low: it drifts. Ice: 1"},
                          {"steer", 35, 1, 80, false, "Degrees that the wheels turn"},
                          {"height", .5f, .05f, 5, false, "The way of the springs, in meters. It stands on half of it"},
                          {"boost", 1.5f, 1, 10, false, "Times the speed and the power while Q is down"},
                          {"tracks", 0, 0, 1, true, "It turns on the spot, like a tank"},
                          {"channel", 0, 0, 64, true, "The motor only runs while this channel is on, see FuelConsumptionComponent. 0: always"}},
               .needs = ComponentType::Needs::Solid,
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
