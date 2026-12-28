#include <engine/component.hpp>
#include <engine/math.hpp>
#include <sstream>
using namespace engine;
namespace {
struct Code : Behaviour {
    float hole, seconds, now = -1; // now: how far it is open. -1: not known yet.
    std::vector<std::string> names;
    explicit Code(const Component& c) : hole(c.values.at("hole")), seconds(c.values.at("seconds")) {
        std::istringstream all(c.text);
        for (std::string one; std::getline(all >> std::ws, one, ',');)
            names.push_back(one);
    }
    void start() override {
        for (auto& name : names)
            if (world->find(name).empty())
                throw std::runtime_error("no object is named " + name);
    }
    bool inside(size_t box, Vec3 at) const { // The box is the object's own one, 1 m wide before its size.
        const auto m = world->pose(box);
        const Vec3 to = at - Vec3{m.m[12], m.m[13], m.m[14]};
        for (int k = 0; k < 3; k++) {
            const Vec3 axis{m.m[k * 4], m.m[k * 4 + 1], m.m[k * 4 + 2]};
            if (std::abs(dot(to, axis)) > dot(axis, axis) / 2)
                return false;
        }
        return true;
    }
    void update(float dt) override {
        if (!world->walker())
            return;
        if (names.empty())
            return world->hole(self, hole);
        bool in = false;
        for (auto& name : names)
            for (auto i : world->find(name))
                in |= inside(i, world->middle());
        now = now < 0 || seconds <= 0 ? float(in) : std::clamp(now + (in ? dt : -dt) / seconds, 0.f, 1.f);
        if (now > 0)
            world->open(self, now);
    }
};
Script script({.name = "OpenForPlayerComponent",
               .help = "For a camera outside: the player is never lost behind this. Without a text it gets a hole around the player where it is in front, for a tree, a rail or a wall. With the "
                       "names of boxes it goes away while the player is in one of them, with all in it: the floors above, or the front of a room. The shadow and the body stay, and clicks go through",
               .fields = {{"hole", .75f, 0, 10, false, "Meters around the player. Only without a text"}, {"seconds", .25f, 0, 10, false, "How long it takes to go or come. Only with a text"}},
               .make = makeBehaviour<Code>,
               .text = true,
               .names = true});
}
