#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed;
    int channel;
    bool shows;
    float left = 0, now = 0;
    std::optional<size_t> who;
    std::optional<Vec3> last;
    bool sent = false;
    explicit Code(const Component& c) : speed(c.values.at("speed")), channel(int(c.values.at("channel"))), shows(c.values.at("shows") > 0) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void touch(size_t other, bool begin) override {
        if (begin)
            who = other;
    }
    void update(float dt) override {
        Vec3 way{};
        if (world->walker()) {
            const auto at = world->middle();
            way = last ? (at - *last) * (1 / dt) : Vec3{};
            last = at;
        }
        left -= dt;
        if (const auto i = std::exchange(who, {}); i && (*i == player || world->object(*i).body == Body::Dynamic)) {
            now = length(*i == player ? way : world->physics().velocity(*i)), left = 2;
            tell(now >= speed), sound();
        }
        if (shows && left > 0)
            world->label(world->position(self) + Vec3{0, 1, 0}, std::to_string(int(std::round(now * 3.6f))) + " km/h", sent ? Color{.4f, .95f, .5f} : Color{1, .45f, .35f}, 28);
    }
};
Script script({"SpeedGateComponent",
               "On when the player or a dynamic object goes through it fast enough",
               {{"speed", 5, .1f, 1000, false, "Meters per second"},
                {"shows", 1, 0, 1, true, "It shows the speed for a moment"},
                {"channel", 1, 0, 64, true, "On after somebody was fast enough, until somebody is too slow"}},
               ComponentType::Needs::Solid,
               makeBehaviour<Code>});
}
