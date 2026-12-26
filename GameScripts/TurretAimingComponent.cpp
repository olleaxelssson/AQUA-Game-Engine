#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    enum Who { Player, Named, Aim } who;
    float turn, sees, lead, yaw = 0, pitch = 0;
    int channel;
    bool on = false;
    std::string name;
    std::vector<size_t> targets;
    std::optional<size_t> last;
    Vec3 was, speed;
    explicit Code(const Component& c)
        : who(Who(int(c.values.at("who")))), turn(c.values.at("turn") * pi / 180), sees(c.values.at("sees")), lead(c.values.at("lead")), channel(int(c.values.at("channel"))), name(c.text) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        if (who == Named) {
            for (auto& one : splitNames(name))
                for (auto i : world->find(one))
                    targets.push_back(i);
            if (targets.empty())
                throw std::runtime_error("write the names of its targets");
        }
        const auto turned = world->object(self).transform.rotation;
        yaw = turned.y, pitch = turned.x;
    }
    void tell(bool now) {
        if (channel && now != on)
            world->send(channel, on = now);
    }
    bool clear(Vec3 from, Vec3 to, size_t target) const {
        const auto hit = world->physics().raycast(from, to - from, length(to - from), 0xffff, self);
        return !hit || hit->object == target || int(hit->object) == world->object(self).parent || world->object(hit->object).body != Body::Fixed;
    }
    void update(float dt) override {
        const auto from = world->position(self);
        if (world->hidden().contains(self))
            return tell(false);
        std::optional<Vec3> way;
        if (who == Aim) {
            if (world->walker())
                way = world->aim();
        } else {
            std::optional<size_t> found;
            Vec3 at;
            float best = sees;
            auto look = [&](size_t i, Vec3 to) {
                if (const float far = length(to - from); far < best && far > .1f && clear(from, to, i))
                    best = far, found = i, at = to;
            };
            if (who == Player && world->walker())
                look(player, world->middle());
            for (auto i : targets)
                if (!world->hidden().contains(i))
                    look(i, world->position(i));
            if (found) {
                if (found == last)
                    speed = mix(speed, (at - was) * (1 / dt), std::min(1.f, 5 * dt));
                else
                    speed = {};
                was = at;
                way = at + speed * (lead > 0 ? best / lead : 0) - from;
            }
            last = found;
        }
        if (!way)
            return tell(false);
        auto to = unit(*way);
        if (const int above = world->object(self).parent; above >= 0) {
            auto m = world->pose(size_t(above));
            if (world->object(size_t(above)).body == Body::Dynamic)
                for (int k = 0; k < 12; k++)
                    m.m[k] *= (&world->object(size_t(above)).transform.scale.x)[k / 4];
            auto part = [&](int k) {
                const Vec3 axis{m.m[k * 4], m.m[k * 4 + 1], m.m[k * 4 + 2]};
                return dot(to, axis) / std::max(dot(axis, axis), 1e-6f);
            };
            to = unit(Vec3{part(0), part(1), part(2)});
        }
        const float wantYaw = -std::atan2(to.x, to.z), wantPitch = std::asin(std::clamp(to.y, -1.f, 1.f));
        const float a = wrap(wantYaw - yaw), b = wantPitch - pitch;
        yaw = wrap(yaw + std::clamp(a, -turn * dt, turn * dt)), pitch += std::clamp(b, -turn * dt, turn * dt);
        world->move(self, world->object(self).transform.position, {pitch, yaw, 0});
        tell(std::abs(a) + std::abs(b) < .07f + turn * dt);
    }
};
Script script({.name = "TurretAimingComponent",
               .help = "Turns its blue axis to a target. For a gun, add WeaponComponent with Channel and the same channel. Inside a WheeledVehicleComponent it is the gun of a tank",
               .fields = {{"who", 0, 0, 2, true, "Player, the objects with the names in the text, or where the player looks", "Player\0Named objects\0Where the player looks\0"},
                          {"turn", 90, 1, 3600, false, "Degrees per second"},
                          {"sees", 25, .1f, 1000, false, "Meters"},
                          {"lead", 0, 0, 1000, false, "Speed of its bullets, so that it aims ahead of what moves. 0: straight at it"},
                          {"channel", 0, 0, 64, true, "On while it points at the target. 0: none"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
