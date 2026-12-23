#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float ahead, again;
    Act key;
    std::string name;
    float wait = 0;
    std::vector<size_t> all;
    bool down = true;
    explicit Code(const Component& c) : ahead(c.values.at("ahead")), again(c.values.at("again")), key(Act(int(c.values.at("key")))), name(c.text) {}
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    bool pressed(Act act) {
        const bool now = world->held(act);
        return !std::exchange(down, now) && now;
    }
    void start() override {
        all = world->find(name);
        if (all.empty())
            throw std::runtime_error(name.empty() ? "write the name of the things to drop" : "no object is named " + name);
        for (auto i : all)
            world->show(i, false);
    }
    void update(float dt) override {
        wait -= dt;
        if (!pressed(key) || wait > 0 || !world->walker())
            return;
        for (auto i : all)
            if (world->hidden().contains(i)) {
                wait = again, sound();
                world->bring(i, world->middle() + unit(world->ground(world->aim())) * ahead);
                break;
            }
    }
};
Script script({.name = "BombDropComponent",
               .help = "The player drops a hidden object with a key: a bomb, a trap or a lamp. Text: the name that all of them have",
               .fields = {{"ahead", .8f, -100, 100, false, "Meters ahead of the player"},
                          {"again", 1, 0, 3600, false, "Seconds until the next one"},
                          {"key", 4, 0, 6, true, "The key of the player", "Use\0Attack\0Jump\0Dash\0Reload\0Aim\0Crouch\0"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
