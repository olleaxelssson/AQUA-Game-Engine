#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, damage, wait = 0;
    int channel, alarm;
    bool on = false;
    Color color;
    Particles beam;
    explicit Code(const Component& c)
        : reach(c.values.at("reach")), damage(c.values.at("damage")), channel(int(c.values.at("channel"))), alarm(int(c.values.at("alarm"))), color{c.values.at("red"), c.values.at("green"), c.values.at("blue")} {
        beam.glow = 4;
    }
    void tell(bool now) {
        if (alarm && now != on)
            world->send(alarm, on = now);
    }
    void update(float dt) override {
        beam.all.clear(), wait -= dt;
        if (world->hidden().contains(self) || (channel && !world->on(channel)))
            return tell(false);
        const auto m = world->pose(self);
        const int axis = world->plane() == Plane::None ? 8 : 0;
        const auto from = world->position(self), way = unit(Vec3{m.m[axis], m.m[axis + 1], m.m[axis + 2]});
        const auto hit = world->physics().raycast(from, way, reach, 0xffff, self);
        float far = hit ? hit->distance : reach;
        bool body = false;
        if (world->walker() && world->riding() != self) {
            const auto to = world->middle() - from;
            const float along = std::clamp(dot(to, way), 0.f, far);
            auto off = to - way * along;
            const float half = world->plane() == Plane::None ? .55f : world->plane() == Plane::Side ? .25f : 0;
            off.y -= std::clamp(off.y, -half, half);
            if (length(off) < .33f)
                body = true, far = along;
        }
        if (damage > 0 && wait <= 0 && (body || hit)) {
            wait = .2f;
            world->hurt(body ? player : hit->object, damage * .2f, from);
        }
        addLine(beam, from, from + way * far, color, std::max(.07f, far / 220));
        if (body || hit)
            beam.all.push_back({from + way * far, {}, color, .8f, .35f, 0});
        tell(body || (hit && world->object(hit->object).body == Body::Dynamic));
    }
    const Particles* particles() override { return &beam; }
};
Script script({"LaserBeamComponent",
               "A beam along the blue axis. It hurts what it hits, and turns a channel on while the player or a dynamic object is in it",
               {{"reach", 20, .1f, 1000, false, "Meters"},
                {"damage", 20, 0, 100000, false, "Health per second. 0: only an alarm"},
                {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"},
                {"alarm", 0, 0, 64, true, "On while something is in the beam. 0: none"},
                {"red", 1, 0, 1, false, "Color"},
                {"green", .15f, 0, 1, false, "Color"},
                {"blue", .1f, 0, 1, false, "Color"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
