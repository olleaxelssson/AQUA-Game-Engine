#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float sees, angle;
    int channel;
    bool sent = false;
    explicit Code(const Component& c) : sees(c.values.at("sees")), angle(c.values.at("angle") * pi / 360), channel(int(c.values.at("channel"))) {}
    bool look() const {
        if (!world->walker() || world->hidden().contains(self))
            return false;
        const auto from = world->position(self), way = world->middle() - from;
        const float far = length(way);
        if (far > sees)
            return false;
        if (far < .1f)
            return true;
        const auto pose = world->pose(self);
        const int axis = world->plane() == Plane::None ? 8 : 0; // Its blue axis. In 2D: to its right.
        if (dot(unit(Vec3{pose.m[axis], pose.m[axis + 1], pose.m[axis + 2]}), unit(way)) < std::cos(angle))
            return false;
        return !world->physics().raycast(from, way, far, 0xffff, self); // Nothing in between.
    }
    void update(float) override {
        if (const bool on = look(); on != sent)
            world->send(channel, sent = on);
    }
};
Script script({"Sight",
               "Turns a channel on while it sees the player: guards, cameras and traps. Walls hide the player",
               {{"sees", 12, .1f, 1000, false, "Meters"},
                {"angle", 90, 1, 360, false, "Degrees from side to side, around its blue axis"},
                {"channel", 1, 1, 64, true, "On while it sees the player"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
} // namespace
