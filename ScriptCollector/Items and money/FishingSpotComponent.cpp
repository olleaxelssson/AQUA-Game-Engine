#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float least, most, time, reach;
    std::string words;
    float wait = 0, left = 0;
    int step = 0;
    std::string says;
    std::minstd_rand random{std::random_device{}()};
    explicit Code(const Component& c) : least(c.values.at("least")), most(c.values.at("most")), time(c.values.at("time")), reach(c.values.at("reach")), words(c.text) {}
    float any(float low, float high) {
        return low + (high - low) * float(random() % 10001) / 10000;
    }
    float away() const { return world->walker() ? length(world->middle() - world->position(self)) : 1e9f; }
    void sound() {
        if (!world->object(self).sound.file.empty())
            world->play(self);
    }
    void start() override {
        if (words.empty())
            throw std::runtime_error("write the words");
    }
    void update(float dt) override {
        const float far = away();
        if (far > reach)
            return void(step = 0);
        const auto over = world->position(self) + Vec3{0, .8f, 0};
        if (left > 0)
            left -= dt, world->label(over, says, {.8f, .95f, 1}, 24);
        if (step == 0) {
            if (world->use(Act::Use, "Fish", far))
                step = 1, wait = any(std::min(least, most), std::max(least, most)), left = 0;
            return;
        }
        wait -= dt;
        const bool now = world->use(Act::Use, step == 1 ? "Wait..." : "Now!", far);
        if (step == 1 && now)
            step = 0, says = "Too early", left = 1.5f;
        else if (step == 1 && wait <= 0)
            step = 2, wait = time, sound();
        else if (step == 2 && now) {
            const auto all = splitNames(words, '|');
            says = all[std::min(all.size() - 1, size_t(any(0, float(all.size()))))], left = 2.5f, step = 0;
            for (auto& [name, amount] : Deal::list(says))
                world->keep(name, world->kept(name) + amount);
        } else if (step == 2 && wait <= 0)
            step = 0, says = "It got away", left = 1.5f;
        if (step == 2)
            world->tint(self, {{1, .9f, .3f}, .6f, 1}), world->rumble(.3f, .3f);
    }
};
Script script({.name = "FishingSpotComponent",
               .help = "E throws the line. When it says so, E again quickly. Text: what the player can catch, such as: fish 1 | boot 1 | fish 3",
               .fields = {{"least", 2, .1f, 600, false, "Seconds until a bite, at the least"},
                          {"most", 7, .1f, 600, false, "Seconds until a bite, at the most"},
                          {"time", .9f, .1f, 60, false, "Seconds that the player has"},
                          {"reach", 3, .1f, 100, false, "Meters from the player"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
