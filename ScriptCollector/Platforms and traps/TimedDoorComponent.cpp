#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float x, y, z, opens, waits, closes;
    int channel;
    float time = 1e6f;
    Vec3 home;
    bool was = false;
    explicit Code(const Component& c)
        : x(c.values.at("x")), y(c.values.at("y")), z(c.values.at("z")), opens(c.values.at("opens")), waits(c.values.at("waits")), closes(c.values.at("closes")), channel(int(c.values.at("channel"))) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    bool went() {
        const bool now = world->on(channel);
        return now != std::exchange(was, now) && now;
    }
    void start() override { home = world->object(self).transform.position; }
    void update(float dt) override {
        if (went()) {
            const float all = opens + waits + closes, part = time < opens ? time / opens : time < opens + waits ? 1 : std::max(0.f, (all - time) / closes);
            time = part * opens, sound();
        }
        if (time > opens + waits + closes)
            return;
        time += dt;
        const float part = time < opens ? time / opens : time < opens + waits ? 1 : std::max(0.f, (opens + waits + closes - time) / closes);
        world->move(self, home + Vec3{x, y, z} * ease(part), world->object(self).transform.rotation);
    }
    std::vector<float> save() const override { return {time, float(was)}; }
    void load(const std::vector<float>& v) override { time = v.at(0), was = v.at(1) > 0; }
};
Script script({"TimedDoorComponent",
               "Opens when a channel goes on, waits, and closes by itself",
               {{"x", 0, -1000, 1000, false, "Meters that it moves"},
                {"y", 3, -1000, 1000, false, "Meters that it moves"},
                {"z", 0, -1000, 1000, false, "Meters that it moves"},
                {"opens", .5f, .02f, 600, false, "Seconds to open"},
                {"waits", 3, 0, 3600, false, "Seconds that it stays open"},
                {"closes", 1.5f, .02f, 600, false, "Seconds to close"},
                {"channel", 1, 1, 64, true, "When this channel goes on"}},
               ComponentType::Needs::Still,
               makeBehaviour<Code>});
}
