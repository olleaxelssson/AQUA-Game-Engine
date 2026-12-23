#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach;
    int start_at, channel;
    std::string level;
    explicit Code(const Component& c) : reach(c.values.at("reach")), start_at(int(c.values.at("start_at"))), channel(int(c.values.at("channel"))), level(c.text) {}
    bool on() const { return !channel || world->on(channel); }
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (level.empty())
            throw std::runtime_error("write the file of the level, such as Cave.level");
    }
    void update(float) override {
        const float far = away();
        if (far > reach)
            return;
        if (!on())
            return world->hint("Locked", far);
        if (world->use(Act::Use, "Go in", far))
            sound(), world->leave(level, start_at);
    }
};
Script script({.name = "LevelDoorComponent",
               .help = "The player goes to another level with E. Text: the file of the level, such as Cave.level",
               .fields = {{"start_at", 0, 0, 100, true, "Which start in that level"},
                          {"reach", 2, .1f, 100, false, "Meters from the player"},
                          {"channel", 0, 0, 64, true, "Only while this channel is on. 0: always"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
