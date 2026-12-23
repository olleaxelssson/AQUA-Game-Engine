#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float up, ahead, distance, reach, yaw = 0;
    bool turns, in = false;
    int channel;
    std::string words;
    explicit Code(const Component& c)
        : up(c.values.at("up")), ahead(c.values.at("ahead")), distance(c.values.at("distance")), reach(c.values.at("reach")), turns(c.values.at("turns") > 0), channel(int(c.values.at("channel"))),
          words(c.text.empty() ? "Get in" : c.text) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
    }
    void sit(bool on) {
        if (in == on)
            return;
        in = on;
        if (channel)
            world->send(channel, on);
    }
    float heads() const {
        const auto m = world->pose(self);
        return yawOf({m.m[8], 0, m.m[10]});
    }
    void leave() {
        const auto m = world->pose(self);
        const auto box = world->physics().box(self);
        const auto middle = world->position(self);
        const Vec3 side = unit(flat({m.m[0], 0, m.m[2]})), front = unit(flat({m.m[8], 0, m.m[10]}));
        const float wide = box ? length(box->axes[0]) + length(box->axes[1]) * .5f : 1, deep = box ? length(box->axes[2]) : 1, high = box ? std::abs(box->axes[0].y) + std::abs(box->axes[1].y) + std::abs(box->axes[2].y) : .5f;
        Vec3 to = middle + Vec3{0, high + .1f, 0};
        for (auto way : {side * -(wide + .5f), side * (wide + .5f), front * -(deep + .5f)}) {
            const auto from = middle + Vec3{0, high * .5f, 0};
            if (world->physics().raycast(from, way, length(way) + .35f, 0xffff, self))
                continue;
            const auto floor = world->physics().raycast(from + way, {0, -1, 0}, 3, 0xffff, self);
            const auto feet = floor ? floor->point + Vec3{0, .05f, 0} : from + way;
            if (world->physics().raycast(feet + Vec3{0, .1f, 0}, {0, 1, 0}, 1.7f, 0xffff, self))
                continue;
            to = feet;
            break;
        }
        sit(false), world->place(to);
    }
    void update(float) override {
        auto* walker = world->walker();
        if (!walker || world->hidden().contains(self))
            return sit(false);
        if (!in) {
            const auto box = world->physics().box(self);
            const float far = std::max(0.f, length(world->position(self) - world->middle()) - (box ? length(box->axes[2]) : 0));
            if (far > reach || world->riding())
                return;
            if (world->use(Act::Use, words, far))
                sit(true), yaw = heads(), world->ride(self, {0, up, ahead}, distance);
            return;
        }
        if (world->riding() != self)
            return sit(false);
        if (world->use(Act::Use, "", -1))
            return leave();
        world->ride(self, {0, up, ahead}, distance);
        const float now = heads();
        if (turns)
            world->turn(wrap(now - yaw), 0);
        yaw = now;
    }
};
Script script({.name = "MountRiderComponent",
               .help = "The player gets into this object with E: a car, a boat, a horse. Text: the words, such as Drive. Add WheeledVehicleComponent, BoatHullComponent, AircraftControlComponent or SpaceshipComponent to move it",
               .fields = {{"up", 0, -10, 10, false, "Where the feet of the player are, in meters over the middle"},
                          {"ahead", 0, -20, 20, false, "Meters before the middle"},
                          {"distance", 8, 0, 100, false, "Meters from the camera. 0: as always"},
                          {"reach", 2.5f, .1f, 50, false, "Meters from which the player can get in"},
                          {"turns", 1, 0, 1, true, "The view turns with it. Off for AircraftControlComponent and SpaceshipComponent, which go where the player looks"},
                          {"channel", 0, 0, 64, true, "On while the player sits in it. 0: none"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
