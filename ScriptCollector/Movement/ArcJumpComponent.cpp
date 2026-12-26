#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float height, seconds, wait;
    std::string name;
    size_t target = 0;
    float time = 0;
    Vec3 home;
    explicit Code(const Component& c) : height(c.values.at("height")), seconds(c.values.at("seconds")), wait(c.values.at("wait")), name(c.text) {}
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        const auto all = world->find(name);
        if (all.empty())
            throw std::runtime_error(name.empty() ? "write the name of an object" : "no object is named " + name);
        target = all[0];
        home = world->object(self).transform.position;
    }
    void update(float dt) override {
        time = std::fmod(time + dt, (seconds + wait) * 2);
        const bool back = time >= seconds + wait;
        const float part = std::min(1.f, (back ? time - seconds - wait : time) / seconds);
        const auto to = world->position(target);
        auto t = world->object(self).transform;
        t.position = mix(back ? to : home, back ? home : to, part) + Vec3{0, height * 4 * part * (1 - part), 0};
        world->move(self, t.position, t.rotation);
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
Script script({.name = "ArcJumpComponent",
               .help = "Jumps in an arc to another object and back: a dolphin, a fireball or a fish. Text: the name of that object",
               .fields = {{"height", 3, 0, 1000, false, "Meters up in the middle"},
                          {"seconds", 1.5f, .05f, 600, false, "For one jump"},
                          {"wait", 1, 0, 600, false, "Seconds until the next one"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
