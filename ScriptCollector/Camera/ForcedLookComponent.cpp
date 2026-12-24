#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float seconds, speed;
    int channel;
    float left = 0;
    bool was = false;
    explicit Code(const Component& c) : seconds(c.values.at("seconds")), speed(c.values.at("speed")), channel(int(c.values.at("channel"))) {}
    bool went() {
        const bool now = world->on(channel);
        return now != std::exchange(was, now) && now;
    }
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void update(float dt) override {
        if (went())
            left = seconds;
        if (left <= 0 || !world->walker())
            return;
        left -= dt;
        const auto way = unit(world->position(self) - (world->walker()->feet() + Vec3{0, world->walker()->height() - .15f, 0})), aim = world->aim();
        const float part = approach(speed, dt);
        world->turn(wrap(yawOf(way) - yawOf(aim)) * part, (std::asin(std::clamp(way.y, -1.f, 1.f)) - std::asin(std::clamp(aim.y, -1.f, 1.f))) * part);
    }
    std::vector<float> save() const override { return {float(was), left}; }
    void load(const std::vector<float>& v) override { was = v.at(0) > 0, left = v.at(1); }
};
Script script({"ForcedLookComponent",
               "Turns the eyes of the player to this object when a channel goes on: a surprise, a door or an enemy that comes",
               {{"seconds", 1.5f, .05f, 600, false, "How long the player must look"},
                {"speed", 6, .1f, 100, false, "How fast the view goes there"},
                {"channel", 1, 1, 64, true, "When this channel goes on"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
