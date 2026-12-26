#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float speed, reach, at = 0, now = 0, far = 0;
    int way = 0;
    bool jumped = true;
    std::string name;
    Vec3 a, b;
    Particles cable;
    explicit Code(const Component& c) : speed(c.values.at("speed")), reach(c.values.at("reach")), name(c.text) {}
    void start() override {
        const auto ends = world->find(name);
        const auto end = std::find_if(ends.begin(), ends.end(), [&](size_t i) { return i != self; });
        if (name.empty() || end == ends.end())
            throw std::runtime_error("write the name of the object at the other end");
        a = world->position(self), b = world->position(*end), far = length(b - a);
        if (far < 1)
            throw std::runtime_error("the other end is too near");
        addLine(cable, a, b, {.1f, .1f, .12f}, std::max(.06f, far / 240));
    }
    void update(float dt) override {
        const bool jump = world->held(Act::Jump), hop = !std::exchange(jumped, jump) && jump;
        auto* walker = world->walker();
        if (!walker || world->riding()) {
            way = 0;
            return;
        }
        const float hang = world->plane() == Plane::None ? 2.1f : world->plane() == Plane::Side ? 1.1f : 0;
        if (!way) {
            const auto hands = walker->feet() + Vec3{0, hang, 0};
            const float nearA = length(hands - a), nearB = length(hands - b), near_ = std::min(nearA, nearB);
            if (near_ > reach)
                return;
            if (world->use(Act::Use, "Zipline", near_))
                way = nearA < nearB ? 1 : -1, at = way > 0 ? 0 : far, now = speed / 2;
            return;
        }
        const float slope = (a.y - b.y) / far * float(way);
        now = std::max(speed, now + (9.81f * slope - .25f * now) * dt);
        at += now * dt * float(way);
        if (at < 0 || at > far || world->use(Act::Use, "", -1) || hop) {
            way = 0;
            return world->launch(hop ? .8f : 0);
        }
        world->place(mix(a, b, at / far) - Vec3{0, hang, 0});
    }
    const Particles* particles() override { return &cable; }
};
Script script({.name = "ZiplineComponent",
               .help = "A cable to the object with the name in the text. The player slides along it with E, and jumps off",
               .fields = {{"speed", 6, .1f, 100, false, "The slowest, in meters per second. Downhill it gets faster"},
                          {"reach", 2.5f, .1f, 50, false, "The player can take an end from here, in meters"}},
               .make = makeBehaviour<Code>,
               .text = true, .names = true});
}
