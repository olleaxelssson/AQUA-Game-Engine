#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, angle;
    int channel;
    std::string gives;
    float part = 0, left = 0;
    bool open = false;
    Vec3 home;
    bool sent = false;
    explicit Code(const Component& c) : reach(c.values.at("reach")), angle(c.values.at("angle")), channel(int(c.values.at("channel"))), gives(c.text) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void tell(bool now) {
        if (channel && now != sent)
            world->send(channel, sent = now);
    }
    void start() override {
        if (gives.empty())
            throw std::runtime_error("write the words");
        home = world->object(self).transform.rotation;
    }
    void update(float dt) override {
        if (const float far = away(); !open && far < reach && world->use(Act::Use, "Open", far)) {
            open = true, left = 3, sound(), tell(true);
            for (auto& [name, amount] : Deal::list(gives))
                world->keep(name, world->kept(name) + amount);
        }
        if (left > 0)
            left -= dt, world->label(world->position(self) + Vec3{0, 1.3f, 0}, Deal::say(Deal::list(gives)), {1, .88f, .45f}, 24);
        if (!open || part >= 1)
            return;
        part = std::min(1.f, part + dt / .5f);
        world->move(self, world->object(self).transform.position, home + Vec3{angle * pi / 180 * ease(part), 0, 0});
    }
    std::vector<float> save() const override { return {part, float(open), float(sent)}; }
    void load(const std::vector<float>& v) override { part = v.at(0); open = v.at(1) > 0; tell(v.at(2) > 0); }
};
Script script({.name = "TreasureChestComponent",
               .help = "The player opens it with E, once. It leans back and gives what the text says, such as: coins 20, key 1",
               .fields = {{"reach", 2, .1f, 100, false, "Meters from the player"},
                          {"angle", 70, -180, 180, false, "Degrees that it opens"},
                          {"channel", 0, 0, 64, true, "On when it is open. 0: none"}},
               .needs = ComponentType::Needs::Still,
               .make = makeBehaviour<Code>,
               .text = true});
}
