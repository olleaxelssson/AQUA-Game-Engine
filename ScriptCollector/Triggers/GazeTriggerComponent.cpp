#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, reach, angle;
    int channel;
    bool stays;
    float time = 0;
    bool sent = false;
    explicit Code(const Component& c)
        : seconds(c.values.at("seconds")), reach(c.values.at("reach")), angle(c.values.at("angle")), channel(int(c.values.at("channel"))), stays(c.values.at("stays") > 0) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float dt) override {
        if (stays && sent)
            return;
        bool seen = away() < reach;
        if (seen) {
            const auto eye = world->walker()->feet() + Vec3{0, world->walker()->height() - .15f, 0}, way = world->position(self) - eye;
            seen = length(way) > .1f && dot(unit(way), world->aim()) > std::cos(angle * pi / 180) && [&] { const auto hit = world->physics().raycast(eye, way, length(way)); return !hit || hit->object == self; }();
        }
        time = seen ? time + dt : 0;
        tell(seen && time >= seconds);
    }
    std::vector<float> save() const override { return {float(sent)}; }
    void load(const std::vector<float>& v) override { tell(v.at(0) > 0); }
};
Script script({"GazeTriggerComponent",
               "On when the player looks at this object for some time",
               {{"seconds", 1, 0, 600, false, "How long the player must look"},
                {"reach", 15, .1f, 1000, false, "Meters"},
                {"angle", 6, .5f, 90, false, "Degrees from the middle of the picture"},
                {"stays", 0, 0, 1, true, "It stays on after that"},
                {"channel", 1, 0, 64, true, "On when the player looks at it"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
