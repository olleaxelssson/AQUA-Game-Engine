#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float minutes, reach;
    bool ready;
    std::string gives;
    float left = 0;
    explicit Code(const Component& c) : minutes(c.values.at("minutes")), reach(c.values.at("reach")), ready(c.values.at("ready") > 0), gives(c.text) {}
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (gives.empty())
            throw std::runtime_error("write the words");
        left = ready ? 0 : minutes * 60;
    }
    void update(float dt) override {
        left = std::max(0.f, left - dt);
        const float far = away();
        if (left <= 0)
            world->tint(self, {{1, .85f, .3f}, .25f, .6f});
        if (far > reach)
            return;
        if (left > 0)
            return world->hint("Ready in " + std::to_string(int(left) / 60) + ":" + (int(left) % 60 < 10 ? "0" : "") + std::to_string(int(left) % 60), far);
        if (!world->use(Act::Use, "Take " + Deal::say(Deal::list(gives)), far))
            return;
        left = minutes * 60, sound();
        for (auto& [name, amount] : Deal::list(gives))
            world->keep(name, world->kept(name) + amount);
    }
    std::vector<float> save() const override { return {left}; }
    void load(const std::vector<float>& v) override { left = v.at(0); }
};
Script script({.name = "TimedGiftComponent",
               .help = "A gift that is ready again after some minutes. The player takes it with E. Text: what it gives, such as: coins 50",
               .fields = {{"minutes", 5, .01f, 100000, false, "Until the next one"},
                          {"ready", 1, 0, 1, true, "The first one is ready at once"},
                          {"reach", 2, .1f, 100, false, "Meters from the player"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
