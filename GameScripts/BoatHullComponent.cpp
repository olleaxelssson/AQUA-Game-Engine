#include <engine/component.hpp>
#include <engine/flat.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, power, turn;
    int channel;
    std::set<size_t> water;
    std::minstd_rand random;
    Particles foam;
    struct Drop {
        Vec3 at;
        float age;
    };
    std::vector<Drop> drops;
    float owed = 0;
    explicit Code(const Component& c) : speed(c.values.at("speed")), power(c.values.at("power")), turn(c.values.at("turn") * pi / 180), channel(int(c.values.at("channel"))) {}
    void start() override {
        if (world->object(self).body != Body::Dynamic || world->plane() != Plane::None)
            throw std::runtime_error("its body must be Dynamic, in a 3D level");
    }
    void touch(size_t other, bool begin) override {
        if (other != player && findComponent(world->object(other), "WaterVolumeComponent"))
            begin ? void(water.insert(other)) : void(water.erase(other));
    }
    void update(float dt) override {
        std::erase_if(drops, [&](Drop& d) { return (d.age += dt) > 2; });
        auto& sim = world->physics();
        const auto box = sim.box(self);
        if (water.empty() || !box || world->hidden().contains(self))
            return;
        const auto body = sim.pose(self);
        const Vec3 up = unit(box->axes[1]), ahead = unit(flat(unit(box->axes[2]))), right = cross({0, 1, 0}, ahead);
        const float mass = world->object(self).mass, now = dot(body.velocity, ahead);
        const auto stick = world->riding() == self && (!channel || world->on(channel)) ? world->stick() : Vec3{};
        Vec3 push = right * (-dot(body.velocity, right) * 2);
        if (stick.z != 0)
            push += ahead * std::clamp((stick.z * speed * (stick.z < 0 ? .4f : 1) - now) * 3, -power, power);
        sim.impulse(self, push * (mass * dt));
        const float want = stick.x * turn * std::clamp(.3f + std::abs(now) / 5, 0.f, 1.f) * (now < -.5f ? -1 : 1);
        const auto tilt = flat(body.spin);
        sim.spin(self, body.spin + cross(up, {0, 1, 0}) * (18 * dt) - tilt * std::min(1.f, 4 * dt) + Vec3{0, (want - body.spin.y) * std::min(1.f, 3 * dt), 0});
        if ((owed += std::abs(now) * 4 * dt) > 1 && drops.size() < 300) {
            owed = 0;
            const float off = float(random() % 2001) / 1000 - 1, top = world->position(*water.begin()).y + world->object(*water.begin()).transform.scale.y / 2;
            auto at = body.position - ahead * length(box->axes[2]) + right * (off * length(box->axes[0]));
            at.y = top + .05f;
            drops.push_back({at, 0});
        }
        if (world->riding() == self)
            world->keep("speed", std::round(std::abs(now) * 3.6f));
    }
    const Particles* particles() override {
        foam.all.clear();
        for (auto& d : drops)
            foam.all.push_back({d.at, {}, {.9f, .95f, 1}, .5f * (1 - d.age / 2), .3f + d.age * .6f, 0});
        return &foam;
    }
};
Script script({"BoatHullComponent",
               "A dynamic object that drives in the trigger of a WaterVolumeComponent, with W, A, S and D. Add MountRiderComponent. Its front is its blue axis",
               {{"speed", 12, .5f, 200, false, "The most, in meters per second"},
                {"power", 20, .1f, 500, false, "How fast it gets faster, in m/s each second. The water takes a part of it"},
                {"turn", 60, 1, 360, false, "Degrees per second"},
                {"channel", 0, 0, 64, true, "The motor only runs while this channel is on, see FuelConsumptionComponent. 0: always"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
