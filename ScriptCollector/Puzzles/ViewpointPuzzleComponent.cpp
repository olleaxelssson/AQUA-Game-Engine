#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, angle, seconds;
    int channel;
    std::string name;
    size_t target = 0;
    float time = 0;
    bool sent = false;
    explicit Code(const Component& c)
        : reach(c.values.at("reach")), angle(c.values.at("angle")), seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))), name(c.text) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("it is for 3D levels");
        const auto all = world->find(name);
        if (all.empty())
            throw std::runtime_error(name.empty() ? "write the name of an object" : "no object is named " + name);
        target = all[0];
    }
    void update(float dt) override {
        if (sent || !world->walker())
            return;
        const auto eye = world->walker()->feet() + Vec3{0, world->walker()->height() - .15f, 0};
        const bool fits = length(flat(eye - world->position(self))) < reach && dot(unit(world->position(target) - eye), world->aim()) > std::cos(angle * pi / 180);
        time = fits ? time + dt : std::max(0.f, time - dt * 2);
        if (time > 0)
            world->bar(eye + world->aim() * 2 + Vec3{0, -.4f, 0}, seconds > 0 ? time / seconds : 1, {.6f, .9f, 1});
        if (fits && time >= seconds)
            tell(true), sound();
    }
    std::vector<float> save() const override { return {float(sent)}; }
    void load(const std::vector<float>& v) override { tell(v.at(0) > 0); }
};
Script script({.name = "ViewpointPuzzleComponent",
               .help = "The player must stand here and look at another object for a moment: a picture that fits, or a view from a tower. Text: the name of that object",
               .fields = {{"reach", 1, .1f, 100, false, "Meters from this object"},
                          {"angle", 5, .5f, 90, false, "Degrees from the middle of the picture"},
                          {"seconds", 1, 0, 60, false, "How long"},
                          {"channel", 1, 0, 64, true, "On after that"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
