#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach, every, seconds, wait = 0, left = 0;
    int channel;
    size_t last = SIZE_MAX;
    std::vector<std::string> lines;
    std::minstd_rand random;
    explicit Code(const Component& c) : reach(c.values.at("reach")), every(c.values.at("every")), seconds(c.values.at("seconds")), channel(int(c.values.at("channel"))), lines(splitNames(c.text, '|')) {}
    void start() override {
        random.seed(unsigned(self + 1));
        if (lines.empty())
            throw std::runtime_error("write what it says, with a | between the lines");
    }
    void update(float dt) override {
        wait -= dt, left -= dt;
        if (!world->walker() || world->hidden().contains(self) || length(world->middle() - world->position(self)) > reach)
            return;
        if (wait <= 0 && (!channel || world->on(channel))) {
            wait = every + seconds, left = seconds;
            const auto was = last;
            last = random() % lines.size();
            if (last == was)
                last = (last + 1) % lines.size();
            if (!world->object(self).sound.file.empty())
                world->play(self);
        }
        if (left > 0)
            world->label(world->position(self) + Vec3{0, world->object(self).transform.scale.y * .5f + .9f, 0}, lines[last], {1, 1, 1}, 24);
    }
};
Script script({.name = "DialogueBarkComponent",
               .help = "Says one of its lines over its head when the player is near. Text: Hello! | Nice day | Watch out",
               .fields = {{"reach", 7, .1f, 1000, false, "Meters"},
                          {"every", 8, 0, 3600, false, "Seconds between two lines"},
                          {"seconds", 3, .1f, 60, false, "How long a line shows"},
                          {"channel", 0, 0, 64, true, "Only while this channel is on, such as that of EnemyAIComponent. 0: always"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
